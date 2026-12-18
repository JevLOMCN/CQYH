"""Produce conservative entry-test overlays, never deploy a full settings merge."""
import argparse
import csv
import io
import json
import re
from decimal import Decimal, InvalidOperation
from pathlib import Path

import ws_settings_sync as sync

DISPLAY = {
    "item.txt": ["Name"], "item_armor.txt": ["Name"],
    "scene.txt": ["MapDisplayName", "MapName", "MapDescript"],
    "spell.txt": ["SpellCommonAttribute.Description", "ClientCommonAttribute.AbilityName", "ClientCommonAttribute.AbilityDescribe"],
    "attribute.txt": ["Tip"],
}
IDENTITY = {
    "item.txt": ["Type", "SubType"], "item_armor.txt": ["Type", "SubType", "SubSubType"],
    "scene.txt": ["ExportMapName", "ConfigName"],
    "spell.txt": ["SpellCommonAttribute.ID", "SpellCommonAttribute.Class", "SpellCommonAttribute.RuneSlotID"],
    "attribute.txt": ["Key", "Param1", "Param2"],
}


def read(path):
    text, encoding = sync.decode_text(path.read_bytes())
    return sync.parse_table(text), encoding


def key_names(name, table):
    return sync.KEYS.get(name, [table.headers[0]])


def verify_entry(client, native, output):
    client, native, output = client.resolve(), native.resolve(), output.resolve()
    sync.reject_overlap(output, [client, native])
    output.mkdir(parents=True, exist_ok=True)
    overlay = output / "setting"
    overlay.mkdir(exist_ok=True)
    rows, approved, blocked = [], [], []
    scene_report = []
    for name, fields in DISPLAY.items():
        source, _ = read(client / name)
        target, encoding = read(native / name)
        keys = key_names(name, target)
        src, conflicts, _ = sync.unambiguous_source(source, keys)
        indices = [target.headers.index(k) for k in keys]
        changes = unmatched = skipped = 0
        for row in target.rows:
            key = tuple(row[i] for i in indices)
            candidate = src.get(key)
            if candidate is None:
                unmatched += 1
                continue
            mismatches = []
            for field in IDENTITY[name]:
                if field not in source.headers or field not in target.headers:
                    mismatches.append(field + ": missing")
                elif row[target.headers.index(field)].strip().casefold() != candidate[source.headers.index(field)].strip().casefold():
                    mismatches.append(field)
            if name == "scene.txt":
                scene_report.append({"scene_id": key[0], "native_export": row[target.headers.index("ExportMapName")],
                                     "ws_export": candidate[source.headers.index("ExportMapName")],
                                     "native_name": row[target.headers.index("MapDisplayName")],
                                     "ws_name": candidate[source.headers.index("MapDisplayName")],
                                     "identity_match": not mismatches, "different_identity_columns": mismatches})
            if mismatches:
                skipped += 1
                rows.append([name, "|".join(key), "identity_mismatch", ",".join(mismatches), "", ""])
                continue
            for field in fields:
                if field not in source.headers or field not in target.headers:
                    continue
                i = target.headers.index(field)
                value = candidate[source.headers.index(field)]
                if row[i] != value:
                    rows.append([name, "|".join(key), "display_only", field, row[i], value])
                    row[i] = value
                    changes += 1
        target_bytes = sync.serialize(target, encoding)
        (overlay / name).write_bytes(target_bytes)
        approved.append({"file": name, "scope": "display_only_for_identity_matched_rows",
                         "fields": fields, "changed_cells": changes,
                         "native_rows_without_unambiguous_source": unmatched,
                         "identity_mismatch_rows_preserved": skipped,
                         "source_conflicting_keys_preserved": conflicts,
                         "native_sha256": sync.sha((native / name).read_bytes()),
                         "overlay_sha256": sync.sha(target_bytes)})
    # Class base values are a separate, explicitly bounded update, not part of
    # the label overlay. Do not use a fallback class table with missing classes.
    name = "attributes1.txt"
    source, _ = read(client / name)
    target, encoding = read(native / name)
    class_index = source.headers.index("Class")
    required = {"clsWarrior", "clsMage", "clsRogue", "clsArcher", "clsTaoist", "clsSpear", "clsSorcerer"}
    numeric = True
    for row in source.rows:
        for i, value in enumerate(row):
            if i == class_index or value == "":
                continue
            try:
                if not Decimal(value).is_finite():
                    numeric = False
            except InvalidOperation:
                numeric = False
    merged, comparison = sync.merge_table(name, source, target)
    valid = (source.headers == target.headers and not comparison["full_sync_blocked"] and numeric and
             required <= {row[class_index] for row in source.rows} and
             not comparison["native_only_ids_preserved"])
    class_info = {"file": name, "schema_identical": source.headers == target.headers,
                  "all_seven_class_tokens": required <= {row[class_index] for row in source.rows},
                  "numeric_values_valid": numeric, "comparison": comparison}
    if valid:
        result = sync.serialize(merged, encoding)
        (overlay / name).write_bytes(result)
        approved.append({"file": name, "scope": "seven_class_numeric_base_values",
                         "requires_gameplay_validation": True, "changed_cells": comparison["changed_cells"],
                         "native_sha256": sync.sha((native / name).read_bytes()), "overlay_sha256": sync.sha(result)})
    else:
        blocked.append({"file": name, "reason": "Class schema/key coverage/numeric checks did not all pass"})
    name = "attributes2.txt"
    source, _ = read(client / name)
    target, _ = read(native / name)
    source_classes = sorted({r[source.headers.index("Class")] for r in source.rows})
    native_classes = sorted({r[target.headers.index("Class")] for r in target.rows})
    missing = sorted(required - set(source_classes))
    blocked.append({"file": name, "reason": "Keep full native table: WS omits class formula rows",
                    "missing_ws_classes": missing, "ws_classes": source_classes, "native_classes": native_classes})
    # The new-role values are avatar/equipment template IDs in item_armor, not
    # ordinary item.txt IDs. Read actual config instead of hardcoding them.
    newrole = native.parent.parent / "globalconfig/newroleconfig.lua"
    lua = newrole.read_text(encoding="utf-8-sig")
    birth = re.search(r"nSceneTempID\s*=\s*(\d+)", lua)
    avatar_ids = sorted(set(re.findall(r"n(?:MainHand|Body|Back)\s*=\s*(\d+)", re.sub(r"--[^\n]*", "", lua))))
    src_armor, _ = read(client / "item_armor.txt")
    dst_armor, _ = read(native / "item_armor.txt")
    src_armor_map, _, _ = sync.unambiguous_source(src_armor, ["ID"])
    dst_armor_map, _, _ = sync.unambiguous_source(dst_armor, ["ID"])
    avatars = []
    for ident in avatar_ids:
        a, b = src_armor_map.get((ident,)), dst_armor_map.get((ident,))
        identity_match = bool(a and b and all(a[src_armor.headers.index(field)] == b[dst_armor.headers.index(field)]
                                             for field in IDENTITY["item_armor.txt"]))
        avatars.append({"id": ident, "exists_ws": a is not None, "exists_native": b is not None,
                        "type_identity_match": identity_match,
                        "ws_name": a[src_armor.headers.index("Name")] if a else None})
    born = next((r for r in scene_report if r["scene_id"] == birth[1]), None) if birth else None
    if born:
        terrain = native.parent / "scene" / born["native_export"]
        born["native_terrain_files"] = {suffix: (terrain / (born["native_export"] + suffix)).is_file()
                                         for suffix in (".phx", ".nav", ".scn")}
    report = {"deployed": False, "intended_for": "isolated WS entry-test runtime only",
              "approved_overlays": approved, "blocked_full_table_replacements": blocked,
              "class_base_checks": class_info, "new_role_config": str(newrole),
              "birth_scene": born, "initial_equipment_templates": avatars,
              "limits": "No new IDs, map paths, item rules, spell execution or attribute-effect rules are overwritten. Not a complete WS settings migration; runtime validation remains required."}
    (output / "approved-entry-settings.json").write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding="utf-8")
    with (output / "entry-settings-diff.csv").open("w", encoding="utf-8-sig", newline="") as f:
        writer = csv.writer(f); writer.writerow(["file", "key", "decision", "column", "native", "ws"]); writer.writerows(rows)
    (output / "scene-identity-comparison.json").write_text(json.dumps(scene_report, ensure_ascii=False, indent=2), encoding="utf-8")
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--client-plaintext", type=Path, required=True)
    parser.add_argument("--native-setting", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    report = verify_entry(args.client_plaintext, args.native_setting, args.output)
    print(json.dumps({"deployed": False, "approved_overlay_files": len(report["approved_overlays"]),
                      "birth_scene_identity_match": report["birth_scene"]["identity_match"]}, ensure_ascii=True))

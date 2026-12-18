"""Read WS client Config and stage a schema-aware, non-deploying server merge.

No writes are made to either input directory. Source keys remain external.
"""
from __future__ import annotations

import argparse
import csv
import hashlib
import io
import json
from collections import Counter
from dataclasses import dataclass
from pathlib import Path

SCOPES = {"Both", "Client", "Server", "N/A"}
KEYS = {
    "item.txt": ["ID"], "spell.txt": ["Index"],
    "scene.txt": ["SceneID"], "attribute.txt": ["AttributeID"],
    "attributes1.txt": ["Class", "Level"],
    "attributes2.txt": ["Class", "AttrName"],
}
PRIORITY = tuple(KEYS)


def sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def load_tables(key_path: Path | None, dll: Path | None) -> list[bytes]:
    if key_path is not None:
        blob = key_path.read_bytes()
    elif dll is not None:
        with dll.open("rb") as f:
            f.seek(0x1F21E0)
            blob = f.read(65536)
    else:
        raise ValueError("Supply --keys or --dll; no secret material is embedded")
    if len(blob) != 65536:
        raise ValueError("WS positional table must contain exactly 65536 bytes")
    tables = [blob[i:i + 256] for i in range(0, len(blob), 256)]
    if any(len(set(row)) != 256 for row in tables):
        raise ValueError("Each WS positional row must be a permutation")
    return tables


def decrypt(data: bytes, tables: list[bytes]) -> bytes:
    output = bytearray(len(data))
    for offset, table in enumerate(tables):
        output[offset::256] = data[offset::256].translate(table)
    return bytes(output)


def decode_text(data: bytes) -> tuple[str, str]:
    if data.startswith((b"\xff\xfe", b"\xfe\xff")):
        return data.decode("utf-16"), "utf-16"
    if data.startswith(b"\xef\xbb\xbf"):
        return data.decode("utf-8-sig"), "utf-8-sig"
    for encoding in ("utf-8", "gb18030"):
        try:
            text = data.decode(encoding)
            if "\x00" not in text:
                return text, encoding
        except UnicodeError:
            pass
    raise ValueError("Not recognized as BOM Unicode, UTF-8 or GB18030 text")


def plausible_table(text: str) -> bool:
    lines = text.splitlines()
    return bool(lines and "\t" in lines[0] and
                all(ord(c) >= 32 or c in "\r\n\t" for c in text[:4096]))


def plausible_text(text: str) -> bool:
    sample = text[:4096]
    return bool(sample and all(ord(c) >= 32 or c in "\r\n\t" for c in sample))


def source_text(data: bytes, tables: list[bytes]) -> tuple[str, str, str]:
    for kind, candidate in (("plaintext", data), ("ws-positional", decrypt(data, tables))):
        try:
            text, encoding = decode_text(candidate)
            if plausible_text(text):
                return text, encoding, kind
        except (ValueError, UnicodeError):
            pass
    raise ValueError("Neither the original nor WS-decoded bytes form recognized text")


@dataclass
class Table:
    headers: list[str]
    rows: list[list[str]]
    scopes: list[str] | None
    preamble: list[list[str]]


def parse_table(text: str) -> Table:
    rows = list(csv.reader(io.StringIO(text), delimiter="\t"))
    if not rows or len(rows[0]) < 2:
        raise ValueError("Missing tab-separated header")
    headers = rows.pop(0)
    duplicates = [name for name, count in Counter(headers).items() if name and count > 1]
    if duplicates:
        raise ValueError("Duplicate column names: " + ", ".join(duplicates[:8]))
    scopes = None
    preamble = []
    if rows and sum(value in SCOPES for value in rows[0]) >= max(2, len(rows[0]) // 2):
        scopes = rows.pop(0)
        preamble.append(scopes)
        # Keep the next row in its original position. Some tables have a
        # defaults row here; others have a real ID 0 (e.g. faction relations).
        # Guessing from a leading zero would silently lose valid data.
    clean = []
    for row in rows:
        if not row or not any(row):
            continue
        if len(row) > len(headers) and any(row[len(headers):]):
            raise ValueError("A row has nonempty cells beyond the header")
        clean.append((row + [""] * len(headers))[:len(headers)])
    return Table(headers, clean, scopes, preamble)


def serialize(table: Table, encoding: str) -> bytes:
    text = io.StringIO(newline="")
    writer = csv.writer(text, delimiter="\t", lineterminator="\r\n")
    writer.writerow(table.headers)
    writer.writerows(table.preamble)
    writer.writerows(table.rows)
    return text.getvalue().encode(encoding)


def unambiguous_source(table: Table, names: list[str]) -> tuple[dict, list, int]:
    indices = [table.headers.index(name) for name in names]
    groups = {}
    for row in table.rows:
        key = tuple(row[i] for i in indices)
        if not all(key):
            raise ValueError("Missing key field: " + ",".join(names))
        groups.setdefault(key, []).append(row)
    result, conflicts, collapsed = {}, [], 0
    for key, rows in groups.items():
        variants = set(tuple(row) for row in rows)
        if len(variants) > 1:
            conflicts.append({"key": list(key), "occurrences": len(rows),
                              "different_columns": [name for i, name in enumerate(table.headers)
                                                    if len({row[i] for row in rows}) > 1]})
        else:
            result[key] = rows[0]
            collapsed += len(rows) - 1
    return result, conflicts, collapsed


def merge_table(name: str, source: Table, target: Table) -> tuple[Table, dict]:
    keys = KEYS.get(name.lower(), [target.headers[0]])
    for key in keys:
        if key not in source.headers or key not in target.headers:
            raise ValueError("Primary key missing from one schema: " + key)
    src, conflicts, collapsed = unambiguous_source(source, keys)
    indices = [target.headers.index(name) for name in keys]
    dst_keys = {tuple(row[i] for i in indices) for row in target.rows}
    duplicate_target_keys = [list(key) for key, count in Counter(
        tuple(row[i] for i in indices) for row in target.rows).items() if count > 1]
    protected = {name for i, name in enumerate(target.headers)
                 if target.scopes and i < len(target.scopes) and target.scopes[i] == "Server"}
    shared = [name for name in target.headers if name and name in source.headers and name not in protected]
    sidx = {name: source.headers.index(name) for name in shared}
    didx = {name: target.headers.index(name) for name in shared}
    # These are explicit candidates only; copying same-named cells does not
    # prove enum meanings, references, Lua postprocessing or runtime support.
    changed = matched = chinese = 0
    new_rows = []
    for row in target.rows:
        key = tuple(row[i] for i in indices)
        result = row.copy()
        if key in src:
            matched += 1
            for field in shared:
                value = src[key][sidx[field]]
                if result[didx[field]] != value:
                    changed += 1
                result[didx[field]] = value
                chinese += int(any("\u3400" <= c <= "\u9fff" for c in value))
        new_rows.append(result)
    missing_ids = [list(key) for key in src.keys() - dst_keys]
    retained_ids = [list(key) for key in dst_keys - src.keys()]
    report = {
        "status": "candidate_requires_runtime_validation",
        "key_columns": keys, "source_rows": len(src), "target_rows": len(target.rows),
        "identical_source_duplicates_collapsed": collapsed,
        "conflicting_source_keys_not_applied": conflicts,
        "duplicate_target_keys_preserved": duplicate_target_keys,
        "matched_rows": matched, "changed_cells": changed,
        "chinese_cells_from_client": chinese, "shared_columns": shared,
        "protected_server_columns": sorted(protected),
        "target_only_columns": [h for h in target.headers if h not in source.headers],
        "source_only_columns": [h for h in source.headers if h not in target.headers],
        "client_ids_not_added": sorted(missing_ids),
        "native_only_ids_preserved": sorted(retained_ids),
        "full_sync_blocked": bool(missing_ids or duplicate_target_keys or conflicts),
        "requires_semantic_validation": True,
    }
    return Table(target.headers, new_rows, target.scopes, target.preamble), report


def reject_overlap(output: Path, inputs: list[Path]) -> None:
    for root in inputs:
        if output == root or output.is_relative_to(root) or root.is_relative_to(output):
            raise ValueError("Output and input paths must be disjoint")


def stage(client: Path, settings: Path, output: Path, tables: list[bytes]) -> dict:
    client, settings, output = client.resolve(), settings.resolve(), output.resolve()
    reject_overlap(output, [client, settings])
    if not client.is_dir() or not settings.is_dir():
        raise ValueError("Both input directories must exist")
    output.mkdir(parents=True, exist_ok=True)
    plain = output / "client-config-utf8"
    candidates = output / "setting-candidates"
    plain.mkdir(exist_ok=True)
    candidates.mkdir(exist_ok=True)
    target_map = {p.name.lower(): p for p in settings.glob("*.txt")}
    records = []
    for source_path in sorted(client.glob("*.txt"), key=lambda p: p.name.lower()):
        raw = source_path.read_bytes()
        item = {"file": source_path.name, "source_sha256": sha(raw)}
        try:
            text, encoding, mode = source_text(raw, tables)
            normalized = text.encode("utf-8-sig")
            (plain / source_path.name).write_bytes(normalized)
            item.update({"source_encoding": encoding, "source_mode": mode,
                         "plaintext_sha256": sha(normalized)})
            if not plausible_table(text):
                item["status"] = "non_tabular_snapshot_only"
                records.append(item)
                continue
            source = parse_table(text)
            item.update({"source_columns": len(source.headers), "source_data_rows": len(source.rows)})
            target_path = target_map.get(source_path.name.lower())
            if target_path is None:
                item["status"] = "client_only_no_server_schema"
            else:
                target_raw = target_path.read_bytes()
                target_text, target_encoding = decode_text(target_raw)
                target = parse_table(target_text)
                candidate, comparison = merge_table(source_path.name, source, target)
                result = serialize(candidate, target_encoding)
                (candidates / target_path.name).write_bytes(result)
                item.update(comparison)
                item.update({"target_sha256": sha(target_raw), "candidate_sha256": sha(result),
                             "candidate_encoding": target_encoding, "target_columns": len(target.headers)})
        except (ValueError, UnicodeError, csv.Error) as error:
            item.update({"status": "blocked", "reason": str(error), "full_sync_blocked": True})
        records.append(item)
    summary = {
        "client_config": str(client), "server_settings": str(settings),
        "output": str(output), "deployed": False,
        "warning": "Candidates only; new IDs are never invented. Original server files are untouched. Validate enum meanings, links and loader support before deployment.",
        "source_file_count": len(records),
        "status_counts": dict(Counter(record["status"] for record in records)),
        "priority_tables": {name: next((r for r in records if r["file"].lower() == name),
                                       {"status": "client_table_absent"}) for name in PRIORITY},
        "records": records,
    }
    (output / "sync-report.json").write_text(json.dumps(summary, ensure_ascii=False, indent=2), encoding="utf-8")
    return summary


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--client-config", required=True, type=Path)
    parser.add_argument("--server-settings", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    secret = parser.add_mutually_exclusive_group(required=True)
    secret.add_argument("--keys", type=Path)
    secret.add_argument("--dll", type=Path)
    args = parser.parse_args()
    result = stage(args.client_config, args.server_settings, args.output, load_tables(args.keys, args.dll))
    print(json.dumps({"deployed": False, "source_file_count": result["source_file_count"],
                      "status_counts": result["status_counts"]}, ensure_ascii=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

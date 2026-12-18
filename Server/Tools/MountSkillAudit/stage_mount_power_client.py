"""Stage a WS mount-power table extension; never install or change server data.

Shipping148c90 looks up the exact sum of owned MountPower, without clamping
to the last table row. Preserve every existing client byte, then continue the
last configured tier to the server table ceiling. Do not copy native server
tiers: their attributes and slot counts differ from this WS client profile.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "WsSettingsSync"))
import ws_settings_sync as ws


def table(text: str):
    lines = text.splitlines()
    header = lines[0].split("\t")
    assert len(header) == len(set(header)), "Duplicate columns"
    rows = {}
    for line in lines[2:]:
        if not line:
            continue
        fields = line.split("\t")
        assert len(fields) == len(header), "Invalid TAB column count"
        row = dict(zip(header, fields))
        point = int(row["ID"])
        assert point not in rows, "Duplicate point ID"
        rows[point] = row
    return header, rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--client-config", type=Path, required=True)
    parser.add_argument("--server-power", type=Path, required=True)
    parser.add_argument("--keys", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    keys = ws.load_tables(args.keys, None)
    source = args.client_config / "mount_power.txt"
    raw = source.read_bytes()
    text, encoding, mode = ws.source_text(raw, keys)
    header, rows = table(text)
    _, server = table(ws.source_text(args.server_power.read_bytes(), keys)[0])
    _, mounts = table(ws.source_text((args.client_config / "mount.txt").read_bytes(), keys)[0])
    total = sum(int(row["MountPower"] or 0) for row in mounts.values())
    old_max, ceiling = max(rows), max(server)
    assert set(rows) == set(range(old_max + 1)), "Existing table has interior holes"
    assert old_max < ceiling and total <= ceiling, "No supported extension range"
    last = rows[old_max]
    # NewNode is milestone text, not a persistent bonus: never repeat it.
    appended = []
    for point in range(old_max + 1, ceiling + 1):
        row = dict(last, ID=str(point), NewNode="")
        appended.append("\t".join(row[column] for column in header))
    newline = "\r\n" if "\r\n" in text else "\n"
    candidate = text + ("" if text.endswith(("\r", "\n")) else newline)
    candidate += newline.join(appended) + newline
    plain = candidate.encode(encoding)
    if mode == "ws-positional":
        inverse = [bytes(row.index(value) for value in range(256)) for row in keys]
        encoded = ws.decrypt(plain, inverse)
        assert ws.decrypt(encoded, keys) == plain
    else:
        encoded = plain
    decoded = ws.source_text(encoded, keys)[0]
    _, after = table(decoded)
    assert all(after[point] == row for point, row in rows.items())
    assert all(point in after for point in range(total + 1))
    assert after[213]["MaxSoulSlotCount"] == last["MaxSoulSlotCount"]
    # Encoding is positional, so the unchanged plaintext prefix also remains
    # byte-identical in the encrypted file, including its BOM and metadata.
    assert encoded[:len(raw)] == raw
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / "mount_power.txt").write_bytes(encoded)
    sha = lambda data: hashlib.sha256(data).hexdigest()
    report = {
        "source": str(source), "before_sha256": sha(raw),
        "after_sha256": sha(encoded), "encoding": encoding, "mode": mode,
        "existing_rows_preserved": len(rows), "old_max_points": old_max,
        "new_max_points": ceiling, "new_rows": len(appended),
        "all_mount_points": total,
        "missing_reachable_before": [p for p in range(total + 1) if p not in rows],
        "missing_reachable_after": [],
        "plateau_from": old_max,
        "plateau_lap": int(last["Lap"]),
        "plateau_slots": int(last["MaxSoulSlotCount"]),
        "server_tables_modified": False, "remote_touched": False,
        "gui_verified": False,
    }
    (args.output / "manifest.json").write_text(
        json.dumps(report, ensure_ascii=False, indent=2), encoding="utf-8")
    print(json.dumps(report, ensure_ascii=False, indent=2))


if __name__ == "__main__":
    main()

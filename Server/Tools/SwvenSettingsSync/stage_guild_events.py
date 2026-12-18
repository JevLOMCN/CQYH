"""Overlay guild event costs from guild_activity_green onto the WS server layout."""
import argparse
from pathlib import Path
from shutil import copyfile

def read_rows(path):
    raw = path.read_bytes()
    return [line.split("\t") for line in raw.decode("utf16" if raw.startswith(b"\xff\xfe") else "utf-8-sig").splitlines()]

def stage(server, client, dest):
    server_rows = read_rows(server / "guild_activity.txt")
    client_rows = read_rows(client / "guild_activity_green.txt")
    keys = {(t, str(lvl)) for t in ("3", "4") for lvl in range(1, 7)}
    costs = {tuple(row[:2]): row[16:21] for row in client_rows[3:] if tuple(row[:2]) in keys}
    for row in server_rows[3:]:
        key = tuple(row[:2])
        if key not in keys:
            continue
        price = costs[key]
        level = int(key[1])
        factor = level + 4
        expected = [(30000 if key[0] == "3" else 20000) * factor] + [15000 * factor] * 4
        if list(map(int, price)) != expected or int(row[5]) != (6907 if key[0] == "3" else 6905) or row[6] != "7200":
            raise ValueError(f"Review NPC confirmation and activity duration for {key}")
        row[10:15] = price
        keys.remove(key)
    if keys:
        raise ValueError(f"Missing guild activity rows {sorted(keys)}")
    dest.mkdir(parents=True, exist_ok=True)
    data = "\r\n".join("\t".join(row) for row in server_rows) + "\r\n"
    (dest / "guild_activity.txt").write_bytes(data.encode("utf16"))
    copyfile(Path(__file__).with_name("ws_guild_events.txt"), dest / "ws_guild_events.txt")

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for option in ("server", "client", "dest"):
        parser.add_argument("--" + option, required=True, type=Path)
    args = parser.parse_args()
    stage(args.server, args.client, args.dest)

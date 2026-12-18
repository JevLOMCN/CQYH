"""Validate the trial32 source snapshot or an external Development/Src tree."""
from pathlib import Path
from hashlib import sha256
import argparse
import json

base = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--tree", type=Path, help="Check all 83 inputs in an external Development/Src")
args = parser.parse_args()
root = args.tree or base / "Src"
manifest = json.loads((base / "sources.json").read_bytes())
bad = []
verified = 0
for name, digest in manifest.items():
    if args.tree is None and name == "Core/Inc/SwvenTables.inc":
        continue
    file = root / name
    if not file.is_file() or sha256(file.read_bytes()).hexdigest() != digest:
        bad.append(name)
    else:
        verified += 1
print(f"{verified} verified, {len(bad)} missing or changed")
if bad:
    raise SystemExit("\n".join(bad))


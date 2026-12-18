from pathlib import Path
import hashlib, json, shutil, time

BASE = Path(__file__).resolve().parent
EXE = Path(r"D:/1.05/server-runtime-ws/bin/gameserver/gameserver64_d.exe")
BINARY = BASE / "binary-p13-specials-v2/gameserver64_d.exe"


def sha(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()


backup = BASE / ("deployment-p13-binary-" + time.strftime("%Y%m%d-%H%M%S"))
backup.mkdir()
saved = backup / "0-gameserver64_d.exe"
shutil.copy2(EXE, saved)
assert sha(EXE) == sha(saved)
out = {
    "records": [
        {
            "target": str(EXE),
            "source": str(BINARY.resolve()),
            "backup": str(saved.resolve()),
            "before_sha256": sha(saved),
            "candidate_sha256": sha(BINARY),
            "new_file": False,
        }
    ],
    "status": "prepared",
    "ws_verified": False,
    "gui_verified": False,
    "gate_unchanged": True,
    "config_unchanged": True,
}
path = backup / "manifest.json"
path.write_text(json.dumps(out, ensure_ascii=False, indent=2), encoding="utf-8")
print(path)

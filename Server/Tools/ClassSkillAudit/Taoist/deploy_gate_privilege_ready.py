from pathlib import Path
import hashlib, json, shutil, subprocess, sys, time

BASE = Path(__file__).resolve().parent
RUNTIME = Path(r"D:/1.05/server-runtime-ws")
PY = sys.executable
GATE = RUNTIME / "bin/gateserver/gateserver64_d.exe"
GS = RUNTIME / "bin/gameserver/gameserver64_d.exe"
SRC = BASE / "gate-binary-privilege-ready-20261201-203058/gateserver64_d.exe"


def sha(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()


assert SRC.exists()
gs_sha = sha(GS)
subprocess.run([PY, str(RUNTIME / "ws_runtime.py"), "stop", "--runtime", str(RUNTIME)], check=True)
backup = BASE / ("deployment-gate-privilege-ready-" + time.strftime("%Y%m%d-%H%M%S"))
backup.mkdir()
saved = backup / "0-gateserver64_d.exe"
shutil.copy2(GATE, saved)
shutil.copy2(SRC, GATE)
assert sha(GATE) == sha(SRC)
manifest = {
    "records": [
        {
            "target": str(GATE),
            "source": str(SRC.resolve()),
            "backup": str(saved.resolve()),
            "before_sha256": sha(saved),
            "candidate_sha256": sha(SRC),
        }
    ],
    "status": "applied-awaiting-ready",
    "gate_sha256": sha(GATE),
    "gs_sha256": gs_sha,
    "gs_unchanged": True,
    "note": "WS83 sync_equip_title outbound codec",
}
(backup / "manifest.json").write_text(json.dumps(manifest, ensure_ascii=False, indent=2), encoding="utf-8")
print(json.dumps({"backup": str(backup), "gate": manifest["gate_sha256"], "gs": gs_sha}, ensure_ascii=False))
subprocess.run([PY, str(RUNTIME / "ws_runtime.py"), "start", "--runtime", str(RUNTIME)], check=True)

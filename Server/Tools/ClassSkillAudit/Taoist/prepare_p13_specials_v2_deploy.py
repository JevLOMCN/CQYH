from pathlib import Path
import hashlib, json, shutil, time

BASE = Path(__file__).resolve().parent
RUNTIME = Path(r"D:/1.05/server-runtime-ws")
SETTING = RUNTIME / "bin/commonconfig/setting"
EXE = RUNTIME / "bin/gameserver/gameserver64_d.exe"
CANDIDATE = BASE / "candidate-holy-detonate-v2"
BINARY = BASE / "binary-p13-specials-v3/gameserver64_d.exe"


def sha(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()


def main():
    report = json.loads((CANDIDATE / "manifest.json").read_text(encoding="utf-8"))
    for name, digest in report["input_sha256"].items():
        assert sha(SETTING / name) == digest, f"Baseline drift: {name}"
    assert BINARY.is_file(), BINARY
    backup = BASE / ("deployment-p13-specials-v2-" + time.strftime("%Y%m%d-%H%M%S"))
    backup.mkdir()
    files = [
        (SETTING / "spell.txt", CANDIDATE / "spell.txt"),
        (EXE, BINARY),
    ]
    # mdf unchanged in v2 candidate (copied bytes); skip if identical
    if sha(CANDIDATE / "modifier_tree.mdf") != sha(SETTING / "modifier_tree.mdf"):
        files.insert(1, (SETTING / "modifier_tree.mdf", CANDIDATE / "modifier_tree.mdf"))
    records = []
    for i, (target, source) in enumerate(files):
        saved = backup / f"{i}-{target.name}"
        shutil.copy2(target, saved)
        assert sha(target) == sha(saved)
        records.append(
            {
                "target": str(target),
                "source": str(source.resolve()),
                "backup": str(saved.resolve()),
                "before_sha256": sha(saved),
                "candidate_sha256": sha(source),
                "new_file": False,
            }
        )
    out = {
        "records": records,
        "candidate": str(CANDIDATE.resolve()),
        "binary_sha256": sha(BINARY),
        "status": "prepared",
        "ws_verified": False,
        "gui_verified": False,
        "gate_unchanged": True,
    }
    path = backup / "manifest.json"
    path.write_text(json.dumps(out, ensure_ascii=False, indent=2), encoding="utf-8")
    print(json.dumps({"manifest": str(path), "files": [r["source"] for r in records]}, ensure_ascii=False))


if __name__ == "__main__":
    main()

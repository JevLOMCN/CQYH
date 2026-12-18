"""Prepare SHA-checked deploy for P1-3 specials (GS + holy-detonate config)."""
from pathlib import Path
import hashlib, json, shutil, time

BASE = Path(__file__).resolve().parent
RUNTIME = Path(r"D:/1.05/server-runtime-ws")
SETTING = RUNTIME / "bin/commonconfig/setting"
EXE = RUNTIME / "bin/gameserver/gameserver64_d.exe"
CANDIDATE = BASE / "candidate-holy-detonate"
BINARY = BASE / "binary-p13-specials/gameserver64_d.exe"


def sha(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()


def main():
    report = json.loads((CANDIDATE / "manifest.json").read_text(encoding="utf-8"))
    for name, digest in report["input_sha256"].items():
        assert sha(SETTING / name) == digest, f"Baseline drift: {name}"
    assert BINARY.is_file(), BINARY
    backup = BASE / ("deployment-p13-specials-" + time.strftime("%Y%m%d-%H%M%S"))
    backup.mkdir()
    files = [
        (SETTING / "spell.txt", CANDIDATE / "spell.txt"),
        (SETTING / "modifier_tree.mdf", CANDIDATE / "modifier_tree.mdf"),
        (EXE, BINARY),
    ]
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
    protect = {
        n: sha(SETTING / n)
        for n in (
            "spell_var.txt",
            "aura.txt",
            "npc.txt",
            "new_ai.txt",
            "pet.txt",
            "taoist_moon.txt",
            "taoist_domain.txt",
            "taoist_domain_runes.txt",
            "rune.txt",
        )
        if (SETTING / n).exists()
    }
    out = {
        "records": records,
        "protect_hashes": protect,
        "candidate": str(CANDIDATE.resolve()),
        "binary_sha256": sha(BINARY),
        "mdf_after": report["mdf_after"],
        "status": "prepared",
        "ws_verified": False,
        "gui_verified": False,
        "gate_unchanged": True,
    }
    path = backup / "manifest.json"
    path.write_text(json.dumps(out, ensure_ascii=False, indent=2), encoding="utf-8")
    print(json.dumps({"manifest": str(path), "binary": out["binary_sha256"]}, ensure_ascii=False))


if __name__ == "__main__":
    main()

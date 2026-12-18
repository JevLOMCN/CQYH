"""Stage Holy Beast recast detonate branch; first summon stays on native 1614."""
from pathlib import Path
import argparse, hashlib, json, sys

BASE = Path(__file__).resolve().parent
sys.path.insert(0, str(BASE.parent))
from catalog import ROOT
from native_config import Modifiers, read_table, write_table


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--setting", type=Path, default=ROOT / "setting")
    p.add_argument("--output", type=Path, default=BASE / "candidate-holy-detonate")
    a = p.parse_args()
    a.output.mkdir(exist_ok=True)

    def src(n):
        return a.setting / n if (a.setting / n).is_file() else ROOT / "setting" / n

    tree = Modifiers(src("modifier_tree.mdf"))
    h, rs, e = read_table(src("spell.txt"))
    pre = "SpellCommonAttribute."
    changes = []
    check = detonate = damage = None
    for r in rs:
        if len(r) < len(h):
            continue
        sid = r[h.index(pre + "ID")]
        rune = r[h.index(pre + "RuneSlotID")]
        v = {}
        if sid == "3008" and rune == "1":
            current = r[h.index(pre + "OnExCast1")]
            if current == "1614":
                check = tree.node(0, 268, (3008, 3, 0), "Taoist_Holy")
                detonate = tree.node(0, 268, (3008, 0, 0), "Taoist_Holy")
                tree.link(check, yes=detonate, no=1614)
                v = {"OnExCast1": check}
            else:
                check = int(current)
        elif sid == "30083" and rune == "0":
            if r[h.index(pre + "BeforeEffect")] == "0":
                damage = tree.node(1, 1, ((0, "0"), (4, "X4"), 0), "Taoist_Holy")
                v["BeforeEffect"] = damage
            if r[h.index(pre + "OnCast")] != "103":
                v["OnCast"] = 103
        for k, x in v.items():
            r[h.index(pre + k)] = str(x)
        if v:
            changes.append({"id": int(sid), "rune": int(rune), "fields": v})
    assert any(c["id"] == 30083 for c in changes), changes
    write_table(a.output / "spell.txt", h, rs, e)
    if tree.added:
        tree.write(a.output / "modifier_tree.mdf")
    else:
        (a.output / "modifier_tree.mdf").write_bytes(src("modifier_tree.mdf").read_bytes())
    manifest = {
        "input_sha256": {
            n: hashlib.sha256(src(n).read_bytes()).hexdigest()
            for n in ("spell.txt", "modifier_tree.mdf")
        },
        "mdf_before": tree.count,
        "mdf_after": tree.count + len(tree.added),
        "nodes": tree.added,
        "changes": changes,
        "native_summon_no_branch": 1614,
        "holy_check_node": check,
        "basis": (
            "3008r1 OnExCast1 Char268 phase3 yes/no → detonate or native 1614. "
            "30083 OnCast=103 AoE scan + Bullet1 X4 rate. "
            "Sacrifice attack-buff / consecutive player reduction still pending."
        ),
        "gui_verified": False,
        "ws_verified": False,
        "deployment_ready": False,
    }
    (a.output / "manifest.json").write_text(
        json.dumps(manifest, ensure_ascii=False, indent=2), encoding="utf-8"
    )
    print(a.output)


if __name__ == "__main__":
    main()

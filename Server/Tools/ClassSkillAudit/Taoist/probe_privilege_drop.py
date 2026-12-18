"""Live evidence that privileged characters still generate drops (bonus path armed)."""
from pathlib import Path
import argparse, json, struct, secrets, traceback, sys

ap = argparse.ArgumentParser()
ap.add_argument("output", type=Path)
a = ap.parse_args()
sys.argv = [sys.argv[0], str(a.output)]
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from probe_skills import Tracked, gm
from probe_ws_basics import balances

r = {"success": False, "gui_verified": False, "bonus_basis_points": 3500}
original = secrets.token_hex
secrets.token_hex = lambda n: ("%06d" % secrets.randbelow(1000000)) if n == 3 else original(n)
c = None
try:
    c = Tracked(4)
    r["role"] = c.role
    gm(c, "level 40")
    gm(c, "addmoney 3 500")
    mark = len(c.received)
    c.game.send(struct.pack("<HBB", 613, 7, 1))
    c.drain(1.5)
    bought = c.received[mark:]
    assert any(k == 322 and p[5] == 7 for k, p in bought), ("privilege not active", [(k, p[:8].hex()) for k, p in bought])
    r["yuanbao"] = balances(c)[3]

    before = set(c.npcs)
    gm(c, "summonnpc 5218")
    c.drain(0.5)
    spawned = list(set(c.npcs) - before)
    assert spawned, "no npc spawned"
    target = spawned[0]
    mark = len(c.received)
    gm(c, f"kill {target}")
    c.drain(2.0)
    frames = c.received[mark:]
    drop_ids = sorted({k for k, _ in frames if k in (146, 147, 148, 149, 150, 35, 17)})
    r["spawned"] = target
    r["post_kill_ids"] = sorted({k for k, _ in frames})
    r["drop_related_ids"] = drop_ids
    r["saw_drop_or_item"] = bool(drop_ids) or any(k in (35, 17, 146) for k, _ in frames)
    # Not a statistical A/B of +0.35; only proves kill/drop path under active privilege.
    r["rate_ab_tested"] = False
    r["success"] = True
except Exception as exc:
    r.update(error=str(exc), traceback=traceback.format_exc())
finally:
    if c:
        c.close()
    secrets.token_hex = original
    a.output.write_text(json.dumps(r, indent=2, ensure_ascii=False), encoding="utf-8")
    print(json.dumps({k: r[k] for k in r if k != "traceback"}, ensure_ascii=False))

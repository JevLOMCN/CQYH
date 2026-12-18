"""Dump packets around privilege buy / title equip for codec diagnosis."""
from pathlib import Path
import argparse, json, struct, secrets, traceback, sys

ap = argparse.ArgumentParser()
ap.add_argument("output", type=Path)
a = ap.parse_args()
sys.argv = [sys.argv[0], str(a.output)]

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from probe_skills import Tracked, gm
from probe_ws_basics import balances

r = {"success": False, "gui_verified": False}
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
    c.drain(2.0)
    r["after_buy"] = [{"id": k, "len": len(p), "hex": p[:24].hex()} for k, p in c.received[mark:]]
    r["balances"] = balances(c)
    mark = len(c.received)
    c.game.send(struct.pack("<HB", 145, 147))
    c.drain(2.0)
    r["after_equip"] = [{"id": k, "len": len(p), "hex": p[:24].hex()} for k, p in c.received[mark:]]
    r["errors_equip"] = list(c.errors[-8:])
    mark = len(c.received)
    c.game.send(struct.pack("<H", 146))
    c.drain(2.0)
    r["after_hide"] = [{"id": k, "len": len(p), "hex": p[:24].hex()} for k, p in c.received[mark:]]
    r["errors_hide"] = list(c.errors[-8:])
    r["success"] = True
except Exception as exc:
    r.update(error=str(exc), traceback=traceback.format_exc())
finally:
    if c:
        c.close()
    secrets.token_hex = original
    a.output.write_text(json.dumps(r, indent=2, ensure_ascii=False), encoding="utf-8")
    print(json.dumps({k: r[k] for k in r if k != "traceback"}, ensure_ascii=False))

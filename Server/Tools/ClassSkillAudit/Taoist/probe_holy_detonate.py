"""3008r1: recast while Holy Beast lives detonates 30083 and removes the pet."""
from pathlib import Path
import argparse, json, secrets, struct, sys, time, traceback

BASE = Path(__file__).resolve().parent
sys.path.insert(0, str(BASE.parent))
from live_helpers import Checked, learn_book_owned
from probe_skills import gm, spawn_owned_npc
from probe_archer_reactive import hits
from probe_rogue_core import point_cast
from probe_core import equip
from probe_pet import enter_private


def main():
    p = argparse.ArgumentParser()
    p.add_argument("output", type=Path)
    p.add_argument("--window-confirmed", action="store_true")
    a = p.parse_args()
    assert a.window_confirmed
    c = None
    fixtures = set()
    r = {
        "success": False,
        "skill": 3008,
        "rune": 1,
        "owned_roles_only": True,
        "gui_verified": False,
        "sacrifice_buff_pending": True,
    }
    old = secrets.token_hex
    secrets.token_hex = lambda n: ("%06d" % secrets.randbelow(1000000)) if n == 3 else old(n)
    try:
        c = Checked(4)
        r["role"] = c.role
        assert c.role != 192
        gm(c, "level 60")
        gm(c, "fullhp")
        gm(c, "fullmp")
        enter_private(c)
        gm(c, "god 1")
        equip(c, 99900038)
        for sid in (3101, 3022):
            if sid in c.book:
                gm(c, f"forgetspell {sid}")
        r["normal_book_learning"] = learn_book_owned(c, 33008, 3008)
        gm(c, "equiprune 3008 1")
        assert c.book[3008]["rune"] == 1
        gm(c, "additem 40103 40")
        gm(c, "fullmp")
        point_cast(c, 3008, *c.position, 1)
        c.drain(3.0)
        pets = [
            o
            for o, n in c.npcs.items()
            if n.get("template") == 9298 and o in c.actors and o not in c.dead
        ]
        assert len(pets) == 1, ("Expected Holy Beast before detonate", pets)
        pet = pets[0]
        r["pet_before"] = pet
        ox, oy = c.position
        # Place witnesses on the detonate cell so 3x3 RangeParam1 can see them.
        from probe_archer_mines import jump
        targets = []
        for dx, dy in ((0, 0), (32, 0)):
            jump(c, ox + dx, oy + dy)
            c.drain(0.2)
            tid = spawn_owned_npc(c, 951)
            targets.append(tid)
            fixtures.add(tid)
        jump(c, ox, oy)
        c.drain(0.3)
        mark = len(c.received)
        point_cast(c, 3008, ox, oy, 2)
        c.drain(2.5)
        alive = [
            o
            for o, n in c.npcs.items()
            if n.get("template") == 9298 and o in c.actors and o not in c.dead
        ]
        boom = [
            h
            for h in hits(c.received[mark:])
            if h["spell"] == 30083 and h["delta"] < 0
        ]
        r["pets_after"] = alive
        r["detonate_hits"] = boom
        assert not alive, ("Holy Beast still alive after recast", alive)
        notices = [e for e in c.errors if e == "Game returned error 9473"]
        business = [e for e in c.errors if e != "Game returned error 9473"]
        r["pet_success_notifications"] = notices
        assert not business, business
        assert boom, ("No 30083 damage after holy detonate", c.errors, hits(c.received[mark:])[:12])
        c.game.send(struct.pack("<HI", 1007, 0x5842))
        assert c.wait(1010)
        r["success"] = True
    except Exception as exc:
        r.update(error=str(exc), traceback=traceback.format_exc(), errors=c.errors if c else [])
    finally:
        if c:
            for oid in list(fixtures):
                if oid not in getattr(c, "dead", ()):
                    try:
                        gm(c, f"kill {oid}")
                    except Exception:
                        pass
            c.close()
        secrets.token_hex = old
        a.output.write_text(json.dumps(r, ensure_ascii=False, indent=2), encoding="utf-8")
    print(json.dumps({k: r.get(k) for k in ("success", "detonate_hits", "pets_after", "error")}, ensure_ascii=True))
    return 0 if r["success"] else 1


if __name__ == "__main__":
    raise SystemExit(main())

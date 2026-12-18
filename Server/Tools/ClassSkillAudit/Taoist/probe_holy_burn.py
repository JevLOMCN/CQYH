"""3008 rune1 Holy Beast: natural 6049 hit applies burn aura 60490."""
from pathlib import Path
import argparse, json, secrets, struct, sys, time, traceback

BASE = Path(__file__).resolve().parent
sys.path.insert(0, str(BASE.parent))
from live_helpers import Checked, learn_book_owned
from probe_skills import gm, spawn_owned_npc
from probe_archer_reactive import cast, hits, auras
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
    target = None
    r = {
        "success": False,
        "skill": 3008,
        "rune": 1,
        "owned_roles_only": True,
        "gui_verified": False,
        "god_for_outgoing_only": True,
        "natural_rng_only": True,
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
        gm(c, "additem 40103 30")
        gm(c, "fullmp")
        point_cast(c, 3008, *c.position, 1)
        c.drain(3.0)
        pets = [
            o
            for o, n in c.npcs.items()
            if n.get("template") == 9298 and o in c.actors and o not in c.dead
        ]
        assert len(pets) == 1, ("Expected one Holy Beast 9298", pets, c.npcs)
        pet = pets[0]
        r["pet"] = pet
        target = spawn_owned_npc(c, 951)
        mark = len(c.received)
        deadline = time.monotonic() + 90
        serial = 1
        burns = []
        hit6049 = []
        while time.monotonic() < deadline and not burns:
            cast(c, 3000, target, serial)
            serial = (serial + 1) & 255
            c.drain(1.0)
            hit6049 = [
                h
                for h in hits(c.received[mark:])
                if h["caster"] == pet and h["target"] == target and h["spell"] == 6049 and h["delta"] < 0
            ]
            burns = [
                s
                for s in auras(c.received[mark:], target)
                if s["aura"] == 60490
            ]
            if hit6049 and not burns:
                # Allow after-effect settle.
                c.drain(1.5)
                burns = [s for s in auras(c.received[mark:], target) if s["aura"] == 60490]
        r["holy_hits"] = hit6049
        r["burn_states"] = burns
        assert hit6049, "Holy Beast never dealt real 6049 damage"
        assert burns, ("No burn aura 60490 after 6049 hits", hit6049[:5])
        # Duration should reflect native X1=3000ms scale (allow packet jitter).
        assert burns[0]["duration"] >= 2500, burns
        c.game.send(struct.pack("<HI", 1007, 0x5840))
        assert c.wait(1010)
        r["success"] = True
    except Exception as exc:
        r.update(error=str(exc), traceback=traceback.format_exc(), errors=c.errors if c else [])
    finally:
        if c and target and target not in getattr(c, "dead", ()):
            try:
                gm(c, f"kill {target}")
            except Exception:
                pass
        if c:
            c.close()
        secrets.token_hex = old
        a.output.write_text(json.dumps(r, ensure_ascii=False, indent=2), encoding="utf-8")
    print(
        json.dumps(
            {k: r[k] for k in ("success", "holy_hits", "burn_states", "error") if k in r},
            ensure_ascii=True,
        )
    )
    return 0 if r["success"] else 1


if __name__ == "__main__":
    raise SystemExit(main())

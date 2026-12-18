"""3018 Qi Wave: paid cast produces 3018 contact (knockback is terrain-sensitive)."""
from pathlib import Path
import argparse, json, secrets, struct, sys, traceback

BASE = Path(__file__).resolve().parent
sys.path.insert(0, str(BASE.parent))
from live_helpers import Checked, learn_book_owned
from probe_skills import gm, spawn_owned_npc
from probe_archer_reactive import hits, auras, cast
from probe_archer_mines import jump
from probe_rogue_core import point_cast
from probe_core import equip, mp, material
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
        "skill": 3018,
        "owned_roles_only": True,
        "gui_verified": False,
        "god_for_outgoing_only": True,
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
        r["normal_book_learning"] = learn_book_owned(c, 33018, 3018)
        for obj in list(c.npcs):
            try:
                gm(c, f"kill {obj}")
            except Exception:
                pass
        c.drain(0.5)
        target = spawn_owned_npc(c, 951)
        c.drain(0.8)
        tpos = c.actors.get(target)
        assert isinstance(tpos, tuple), tpos
        jump(c, tpos[0] - 48, tpos[1])
        c.drain(1.0)
        # Wait out any auto-attack busy state.
        c.errors.clear()
        gm(c, "fullmp")
        before_mp = mp(c.received)
        before_runes = material(c)
        mark = len(c.received)
        err = len(c.errors)
        point_cast(c, 3018, tpos[0], tpos[1], 71)
        c.drain(4.0)
        contacts = [h for h in hits(c.received[mark:]) if h["caster"] == c.role and h["spell"] == 3018]
        if not contacts:
            # One retry after cast-busy settles.
            c.errors.clear()
            mark = len(c.received)
            cast(c, 3018, target, 72)
            c.drain(4.0)
            contacts = [h for h in hits(c.received[mark:]) if h["caster"] == c.role and h["spell"] == 3018]
        after_pos = c.actors.get(target, tpos)
        moves = [
            {"cmd": k, "hex": b.hex()}
            for k, b in c.received[mark:]
            if k in (44, 49) and len(b) >= 10 and struct.unpack_from("<I", b, 2)[0] == target
        ]
        displaced = (isinstance(after_pos, tuple) and after_pos != tpos) or bool(moves)
        r.update(
            contacts=contacts,
            damage_hits=[h for h in contacts if h["delta"] < 0],
            control_states=[s for s in auras(c.received[mark:], target) if s["caster"] == c.role],
            move_packets=moves,
            target_before=list(tpos),
            target_after=list(after_pos) if isinstance(after_pos, tuple) else after_pos,
            displaced=displaced,
            knockback_verified=displaced,
            payment={
                "mp_before": before_mp,
                "mp_after": mp(c.received),
                "runes_before": before_runes,
                "runes_after": material(c),
            },
            cast_errors=c.errors[err:],
        )
        assert contacts, ("No 3018 contact packet", c.errors[err:], hits(c.received[mark:])[:8])
        assert before_mp - mp(c.received) == 4, "Rank0 MP cost is not 4"
        assert before_runes == material(c), "3018 should not consume bag runes"
        c.game.send(struct.pack("<HI", 1007, 0x5838))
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
            {k: r[k] for k in ("success", "contacts", "displaced", "knockback_verified", "error") if k in r},
            ensure_ascii=True,
        )
    )
    return 0 if r["success"] else 1


if __name__ == "__main__":
    raise SystemExit(main())

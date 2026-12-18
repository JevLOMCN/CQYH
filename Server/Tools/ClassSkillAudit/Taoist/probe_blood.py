"""3010 Blood Devouring: book cast hits, projectile, self heal from damage."""
from pathlib import Path
import argparse, json, secrets, struct, sys, time, traceback

BASE = Path(__file__).resolve().parent
sys.path.insert(0, str(BASE.parent))
from live_helpers import Checked, learn_book_owned
from probe_skills import gm, spawn_owned_npc
from probe_archer_reactive import cast, hits
from probe_rogue_sacrifice import hp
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
        "skill": 3010,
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
        equip(c, 99900038)
        for sid in (3101, 3022):
            if sid in c.book:
                gm(c, f"forgetspell {sid}")
        r["normal_book_learning"] = learn_book_owned(c, 33010, 3010)
        gm(c, "additem 40103 30")
        attackers = {spawn_owned_npc(c, 951) for _ in range(5)}
        end = time.monotonic() + 20
        while hp(c)[1] - hp(c)[0] < 100 and time.monotonic() < end:
            c.drain(0.4)
        for obj in list(attackers):
            gm(c, f"kill {obj}")
        gm(c, "god 1")
        # Wait until current HP is stable under god.
        prev = hp(c)[0]
        for _ in range(8):
            c.drain(0.5)
            cur = hp(c)[0]
            if cur == prev:
                break
            prev = cur
        assert hp(c)[1] - hp(c)[0] >= 40, "Need missing HP"
        target = spawn_owned_npc(c, 951)
        gm(c, "fullmp")
        before = hp(c)
        before_mp = mp(c.received)
        before_runes = material(c)
        mark = len(c.received)
        err = len(c.errors)
        cast(c, 3010, target, 41)
        c.drain(5.0)
        dmg = [
            h
            for h in hits(c.received[mark:])
            if h["caster"] == c.role and h["target"] == target and h["delta"] < 0 and h["spell"] == 3010
        ]
        projectiles = [b.hex() for k, b in c.received[mark:] if k == 96]
        after = hp(c)
        r["damage_hits"] = dmg
        r["projectiles"] = projectiles[:8]
        r["hp"] = {"before": before, "after": after, "gain": after[0] - before[0]}
        r["payment"] = {
            "mp_before": before_mp,
            "mp_after": mp(c.received),
            "runes_before": before_runes,
            "runes_after": material(c),
        }
        assert dmg, ("No blood damage", c.errors[err:])
        assert after[0] > before[0], ("No lifesteal HP gain", before, after)
        assert before_mp - mp(c.received) == 4, "Rank0 MP cost is not 4"
        assert before_runes - material(c) == 1, "Expected one rune"
        assert projectiles, "No projectile cue"
        assert not c.errors[err:], c.errors[err:]
        c.game.send(struct.pack("<HI", 1007, 0x5835))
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
    print(json.dumps({k: r[k] for k in ("success", "damage_hits", "hp", "error") if k in r}, ensure_ascii=True))
    return 0 if r["success"] else 1


if __name__ == "__main__":
    raise SystemExit(main())

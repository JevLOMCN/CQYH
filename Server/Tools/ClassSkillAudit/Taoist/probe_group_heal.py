"""3012 Mass Healing: two owned taoists injure each other with 3005, then mass heal."""
from pathlib import Path
import argparse, json, secrets, struct, sys, time, traceback

BASE = Path(__file__).resolve().parent
sys.path.insert(0, str(BASE.parent))
from live_helpers import Checked, learn_book_owned
from probe_skills import gm, wait_for_private_players
from probe_archer_reactive import cast
from probe_archer_mines import jump
from probe_rogue_sacrifice import hp
from probe_core import equip, mp, material
from probe_pet import enter_private


def injure_one(attacker, victim, need=100):
    if 3005 not in attacker.book:
        learn_book_owned(attacker, 33005, 3005)
    gm(attacker, "additem 40103 40")
    gm(attacker, "fullmp")
    jump(attacker, victim.position[0] - 32, victim.position[1])
    attacker.drain(0.4)
    serial = 1
    until = time.monotonic() + 45
    while hp(victim)[1] - hp(victim)[0] < need and time.monotonic() < until:
        cast(attacker, 3005, victim.role, serial)
        serial += 1
        attacker.drain(1.3)
        victim.drain(0.2)
        if serial % 8 == 0:
            gm(attacker, "fullmp")
            gm(attacker, "additem 40103 10")
    assert hp(victim)[1] - hp(victim)[0] >= need, ("Insufficient injury", victim.role, hp(victim))


def injure_pair(a, b, need=100):
    injure_one(b, a, need)
    injure_one(a, b, need)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("output", type=Path)
    p.add_argument("--window-confirmed", action="store_true")
    a = p.parse_args()
    assert a.window_confirmed
    c = v = None
    r = {"success": False, "skill": 3012, "owned_roles_only": True, "gui_verified": False}
    old = secrets.token_hex
    secrets.token_hex = lambda n: ("%06d" % secrets.randbelow(1000000)) if n == 3 else old(n)
    try:
        c = Checked(4)
        v = Checked(4)
        r.update(caster=c.role, ally=v.role)
        assert 192 not in (c.role, v.role)
        for who in (c, v):
            gm(who, "level 60")
            gm(who, "fullhp")
            gm(who, "fullmp")
            gm(who, "pk 3")
            enter_private(who)
        wait_for_private_players((c, v))
        equip(c, 99900038)
        equip(v, 99900038)
        for who in (c, v):
            for sid in (3101, 3022):
                if sid in who.book:
                    gm(who, f"forgetspell {sid}")
        injure_pair(c, v, 80)
        jump(c, v.position[0] - 32, v.position[1])
        c.drain(0.4)
        r["normal_book_learning"] = learn_book_owned(c, 33012, 3012)
        gm(c, "additem 40103 30")
        gm(c, "fullmp")
        ctrl_c0, ctrl_v0 = hp(c), hp(v)
        c.drain(2)
        v.drain(0.1)
        ctrl_c1, ctrl_v1 = hp(c), hp(v)
        r["passive_control"] = {
            "caster": {"before": ctrl_c0, "after": ctrl_c1, "gain": ctrl_c1[0] - ctrl_c0[0]},
            "ally": {"before": ctrl_v0, "after": ctrl_v1, "gain": ctrl_v1[0] - ctrl_v0[0]},
        }
        before_c, before_v = hp(c), hp(v)
        before_mp = mp(c.received)
        before_runes = material(c)
        mark = len(c.received)
        err = len(c.errors)
        cast(c, 3012, c.role, 31)
        c.drain(3.5)
        v.drain(0.5)
        after_c, after_v = hp(c), hp(v)
        r["hp"] = {
            "caster": {"before": before_c, "after": after_c, "gain": after_c[0] - before_c[0]},
            "ally": {"before": before_v, "after": after_v, "gain": after_v[0] - before_v[0]},
        }
        r["payment"] = {
            "mp_before": before_mp,
            "mp_after": mp(c.received),
            "runes_before": before_runes,
            "runes_after": material(c),
        }
        tick = before_c[1] // 75 + 1
        assert r["hp"]["caster"]["gain"] > r["passive_control"]["caster"]["gain"] + tick, r
        assert r["hp"]["ally"]["gain"] > r["passive_control"]["ally"]["gain"] + tick, r
        assert before_mp - mp(c.received) == 33, "Rank0 MP cost is not 33"
        assert before_runes == material(c), "3012 should not consume bag runes"
        assert not c.errors[err:], c.errors[err:]
        c.game.send(struct.pack("<HI", 1007, 0x5832))
        assert c.wait(1010)
        r["success"] = True
    except Exception as exc:
        r.update(error=str(exc), traceback=traceback.format_exc(), errors=(c.errors if c else []) + (v.errors if v else []))
    finally:
        for who in (v, c):
            if who:
                who.close()
        secrets.token_hex = old
        a.output.write_text(json.dumps(r, ensure_ascii=False, indent=2), encoding="utf-8")
    print(json.dumps({k: r[k] for k in ("success", "hp", "payment", "error") if k in r}, ensure_ascii=True))
    return 0 if r["success"] else 1


if __name__ == "__main__":
    raise SystemExit(main())

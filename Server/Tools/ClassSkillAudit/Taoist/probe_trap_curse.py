"""3011 Demon Binding: normal book, monster trap aura, natural expiry, player exclusion."""
from pathlib import Path
import argparse, json, secrets, struct, sys, time, traceback

BASE = Path(__file__).resolve().parent
sys.path.insert(0, str(BASE.parent))
from live_helpers import Checked, learn_book_owned
from probe_skills import gm, spawn_owned_npc, wait_for_private_players
from probe_archer_reactive import cast, auras
from probe_archer_mines import jump
from probe_core import equip, mp, material
from probe_pet import enter_private


def main():
    p = argparse.ArgumentParser()
    p.add_argument("output", type=Path)
    p.add_argument("--window-confirmed", action="store_true")
    a = p.parse_args()
    assert a.window_confirmed
    c = v = None
    target = None
    r = {
        "success": False,
        "skill": 3011,
        "owned_roles_only": True,
        "gui_verified": False,
        "god_for_outgoing_only": True,
    }
    old = secrets.token_hex
    secrets.token_hex = lambda n: ("%06d" % secrets.randbelow(1000000)) if n == 3 else old(n)
    try:
        c = Checked(4)
        v = Checked(4)
        r.update(caster=c.role, other_player=v.role)
        assert 192 not in (c.role, v.role)
        for who in (c, v):
            gm(who, "level 60")
            gm(who, "fullhp")
            gm(who, "fullmp")
            enter_private(who)
        wait_for_private_players((c, v))
        # Park ally far from caster so they cannot break the 3x3 trap by proximity.
        jump(v, c.position[0] + 640, c.position[1] + 640)
        v.drain(0.3)
        gm(c, "god 1")
        equip(c, 99900038)
        for sid in (3101, 3022):
            if sid in c.book:
                gm(c, f"forgetspell {sid}")
        r["normal_book_learning"] = learn_book_owned(c, 33011, 3011)
        assert c.book[3011]["level"] == 0 and c.book[3011]["rune"] == 0
        gm(c, "additem 40103 30")
        target = spawn_owned_npc(c, 951)
        gm(c, "fullmp")
        c.drain(0.3)
        before_mp = mp(c.received)
        before_runes = material(c)
        mark = len(c.received)
        err = len(c.errors)
        cast(c, 3011, target, 11)
        c.drain(3.0)
        monster_states = [
            s
            for s in auras(c.received[mark:], target)
            if s["aura"] in (30110, 30111, 30112) and s["caster"] == c.role
        ]
        r["monster_states"] = monster_states
        r["cast_errors"] = c.errors[err:]
        r["payment"] = {
            "mp_before": before_mp,
            "mp_after": mp(c.received),
            "runes_before": before_runes,
            "runes_after": material(c),
        }
        assert monster_states, ("No trap aura on owned monster", c.errors[err:])
        primary = next(s for s in monster_states if s["aura"] == 30110)
        r["primary_trap"] = primary
        assert before_mp is not None and before_mp - mp(c.received) == 7, "Rank0 MP cost is not 7"
        assert before_runes - material(c) == 1, "Rank0 did not consume one bag rune"
        assert not c.errors[err:], c.errors[err:]

        started = time.monotonic()
        budget_s = max(8.0, primary["duration"] / 1000.0 + 10.0)
        expire_deadline = started + budget_s
        removed_at = None
        while time.monotonic() < expire_deadline:
            if any(
                k == 117 and struct.unpack_from("<II", p, 2) == (target, primary["instance"])
                for k, p in c.received[mark:]
            ):
                removed_at = time.monotonic() - started
                break
            c.drain(0.5)
        r["natural_expiry"] = {
            "removed": removed_at is not None,
            "elapsed_s": removed_at,
            "duration_ms": primary["duration"],
            "waited_budget_s": budget_s,
        }
        assert removed_at is not None, "Trap aura did not naturally expire/remove"
        # Allow early end only if elapsed covers most of reported duration (timer path).
        assert removed_at * 1000 >= primary["duration"] * 0.85, (
            "Trap ended far earlier than reported duration; possible break by proximity/damage",
            r["natural_expiry"],
        )

        # Player exclusion after monster trap finished.
        gm(c, "fullmp")
        jump(c, v.position[0] - 32, v.position[1])
        c.drain(0.5)
        v.drain(0.2)
        mark_p = len(c.received)
        mark_v = len(v.received)
        err_p = len(c.errors)
        before_mp = mp(c.received)
        before_runes = material(c)
        cast(c, 3011, v.role, 12)
        c.drain(3.0)
        v.drain(0.5)
        player_states_c = [
            s
            for s in auras(c.received[mark_p:], v.role)
            if s["aura"] in (30110, 30111, 30112) and s["caster"] == c.role
        ]
        player_states_v = [
            s
            for s in auras(v.received[mark_v:], v.role)
            if s["aura"] in (30110, 30111, 30112) and s["caster"] == c.role
        ]
        r["player_exclusion"] = {
            "caster_view": player_states_c,
            "target_view": player_states_v,
            "errors": c.errors[err_p:],
            "mp_before": before_mp,
            "mp_after": mp(c.received),
            "runes_before": before_runes,
            "runes_after": material(c),
        }
        assert not player_states_c and not player_states_v, "Trap incorrectly applied to player"

        c.game.send(struct.pack("<HI", 1007, 0x5821))
        assert c.wait(1010)
        r["errors"] = c.errors
        r["success"] = True
    except Exception as exc:
        r.update(
            error=str(exc),
            traceback=traceback.format_exc(),
            errors=(c.errors if c else []) + (v.errors if v else []),
        )
    finally:
        if c and target and target not in getattr(c, "dead", ()):
            try:
                gm(c, f"kill {target}")
            except Exception:
                pass
        for who in (v, c):
            if who:
                who.close()
        secrets.token_hex = old
        a.output.write_text(json.dumps(r, ensure_ascii=False, indent=2), encoding="utf-8")
    print(
        json.dumps(
            {
                k: r[k]
                for k in (
                    "success",
                    "caster",
                    "primary_trap",
                    "natural_expiry",
                    "player_exclusion",
                    "error",
                )
                if k in r
            },
            ensure_ascii=True,
        )
    )
    return 0 if r["success"] else 1


if __name__ == "__main__":
    raise SystemExit(main())

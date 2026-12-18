"""3006 Ghost Shield / 3007 Holy Armor: book, self(+ally) aura, attr, expiry rollback."""
from pathlib import Path
import argparse, json, secrets, struct, sys, time, traceback

BASE = Path(__file__).resolve().parent
sys.path.insert(0, str(BASE.parent))
from live_helpers import Checked, learn_book_owned
from probe_skills import gm, wait_for_private_players
from probe_archer_reactive import cast, auras
from probe_archer_mines import jump
from probe_rogue_core import attributes
from probe_core import equip, mp, material
from probe_pet import enter_private

SPEC = {
    3006: {"book": 33006, "aura": 30060, "attrs": (4, 5), "mp": 4},
    3007: {"book": 33007, "aura": 30070, "attrs": (2, 3), "mp": 4},
}


def main():
    p = argparse.ArgumentParser()
    p.add_argument("output", type=Path)
    p.add_argument("--skill", type=int, choices=[3006, 3007], required=True)
    p.add_argument("--window-confirmed", action="store_true")
    a = p.parse_args()
    assert a.window_confirmed
    spec = SPEC[a.skill]
    c = v = None
    r = {
        "success": False,
        "skill": a.skill,
        "owned_roles_only": True,
        "gui_verified": False,
    }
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
            enter_private(who)
        wait_for_private_players((c, v))
        jump(v, c.position[0] + 32, c.position[1])
        v.drain(0.3)
        equip(c, 99900038)
        for sid in (3101, 3022):
            if sid in c.book:
                gm(c, f"forgetspell {sid}")
        r["normal_book_learning"] = learn_book_owned(c, spec["book"], a.skill)
        gm(c, "additem 40103 30")
        gm(c, "fullmp")
        before_self = attributes(c.received)
        before_ally = attributes(v.received)
        before_mp = mp(c.received)
        before_runes = material(c)
        mark = len(c.received)
        mark_v = len(v.received)
        err = len(c.errors)
        cast(c, a.skill, c.role, 21)
        c.drain(2.5)
        v.drain(0.5)
        self_states = [
            s
            for s in auras(c.received[mark:], c.role)
            if s["aura"] == spec["aura"] and s["caster"] == c.role
        ]
        ally_states = [
            s
            for s in auras(v.received[mark_v:], v.role)
            if s["aura"] == spec["aura"] and s["caster"] == c.role
        ]
        # also caster-view ally packets
        ally_from_c = [
            s
            for s in auras(c.received[mark:], v.role)
            if s["aura"] == spec["aura"] and s["caster"] == c.role
        ]
        r["self_states"] = self_states
        r["ally_states"] = ally_states or ally_from_c
        r["payment"] = {
            "mp_before": before_mp,
            "mp_after": mp(c.received),
            "runes_before": before_runes,
            "runes_after": material(c),
        }
        assert self_states, ("No self armor aura", c.errors[err:])
        assert before_mp - mp(c.received) == spec["mp"], "Unexpected MP cost"
        assert before_runes - material(c) == 1, "Expected one rune"
        assert not c.errors[err:], c.errors[err:]
        after_self = attributes(c.received)
        r["attributes"] = {"before": before_self, "after": after_self}
        # Native often raises only the max defense column (3 or 5).
        assert any(
            after_self.get(i, 0) > before_self.get(i, 0) for i in spec["attrs"]
        ), ("Defense attr did not rise", spec["attrs"], before_self, after_self)
        r["ally_buffed"] = bool(r["ally_states"])
        if r["ally_states"]:
            after_ally = attributes(v.received)
            r["ally_attributes"] = {"before": before_ally, "after": after_ally}
            assert any(
                after_ally.get(i, 0) > before_ally.get(i, 0) for i in spec["attrs"]
            ), ("Ally defense attr did not rise", spec["attrs"], before_ally, after_ally)

        primary = self_states[0]
        budget = max(8.0, primary["duration"] / 1000.0 + 8.0)
        started = time.monotonic()
        removed = False
        while time.monotonic() < started + budget:
            if any(
                k == 117 and struct.unpack_from("<II", p, 2) == (c.role, primary["instance"])
                for k, p in c.received[mark:]
            ):
                removed = True
                break
            c.drain(0.5)
        final = attributes(c.received)
        r["expiry"] = {
            "removed": removed,
            "duration_ms": primary["duration"],
            "elapsed_s": time.monotonic() - started if removed else None,
            "attrs_final": final,
        }
        assert removed, "Armor aura did not naturally expire"
        assert all(
            final.get(i, 0) == before_self.get(i, 0) for i in spec["attrs"]
        ), ("Defense failed to roll back", spec["attrs"], final, before_self)

        c.game.send(struct.pack("<HI", 1007, 0x5830 + (a.skill - 3006)))
        assert c.wait(1010)
        r["errors"] = c.errors
        r["success"] = True
    except Exception as exc:
        r.update(error=str(exc), traceback=traceback.format_exc(), errors=(c.errors if c else []) + (v.errors if v else []))
    finally:
        for who in (v, c):
            if who:
                who.close()
        secrets.token_hex = old
        a.output.write_text(json.dumps(r, ensure_ascii=False, indent=2), encoding="utf-8")
    print(json.dumps({k: r[k] for k in ("success", "skill", "self_states", "ally_buffed", "expiry", "error") if k in r}, ensure_ascii=True))
    return 0 if r["success"] else 1


if __name__ == "__main__":
    raise SystemExit(main())

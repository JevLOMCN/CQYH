"""3015 base(r0) and Tiangang(r1): self aura, tao boost, rollback. Skip pure-yang r2."""
from pathlib import Path
import argparse, json, secrets, struct, sys, traceback

BASE = Path(__file__).resolve().parent
sys.path.insert(0, str(BASE.parent))
from live_helpers import Checked, learn_book_owned
from probe_skills import gm
from probe_archer_reactive import auras
from probe_rogue_core import point_cast, attributes
from probe_core import equip, mp, material

# rank0 costs from spell_var; durations X1=6000ms style in var
BRANCH = {
    0: {"mp": 10, "extra_aura": None},
    1: {"mp": 12, "extra_aura": 30151},
}


def main():
    p = argparse.ArgumentParser()
    p.add_argument("output", type=Path)
    p.add_argument("--rune", type=int, choices=[0, 1], required=True)
    p.add_argument("--window-confirmed", action="store_true")
    a = p.parse_args()
    assert a.window_confirmed
    spec = BRANCH[a.rune]
    c = None
    r = {"success": False, "skill": 3015, "rune": a.rune, "owned_roles_only": True, "gui_verified": False}
    old = secrets.token_hex
    secrets.token_hex = lambda n: ("%06d" % secrets.randbelow(1000000)) if n == 3 else old(n)
    try:
        c = Checked(4)
        r["role"] = c.role
        assert c.role != 192
        gm(c, "level 60")
        equip(c, 99900003)
        if 3101 in c.book:
            gm(c, "forgetspell 3101")
        r["normal_book_learning"] = learn_book_owned(c, 33015, 3015)
        if a.rune:
            gm(c, f"equiprune 3015 {a.rune}")
            assert c.book[3015]["rune"] == a.rune
        gm(c, "fullmp")
        before_mp = mp(c.received)
        before_runes = material(c)
        before_attrs = attributes(c.received)
        at = len(c.received)
        err = len(c.errors)
        # Base/Tiangang use normal 34; only pure-yang r2 uses WS33 switch routing.
        point_cast(c, 3015, *c.position, 1)
        c.drain(1.5)
        states = [s for s in auras(c.received[at:], c.role) if s["aura"] == 30150]
        extras = [s for s in auras(c.received[at:], c.role) if s["aura"] == 30151]
        r["states"] = states
        r["extra_states"] = extras
        assert len(states) == 1, ("No 30150", c.errors[err:], states)
        assert abs(states[0]["duration"] - 6000) <= 100, states
        if spec["extra_aura"]:
            assert extras, "Tiangang missing 30151"
        else:
            assert not extras, "Base branch unexpectedly has 30151"
        observed_mp = [struct.unpack_from("<i", p, 2)[0] for k, p in c.received[at:] if k == 79]
        assert before_mp - spec["mp"] in observed_mp, (before_mp, observed_mp, spec["mp"])
        r["payment"] = {
            "mp_before": before_mp,
            "mp_updates": observed_mp,
            "runes_before": before_runes,
            "runes_after": material(c),
        }
        after = attributes(c.received)
        r["attributes"] = {"before": before_attrs, "after": after}
        assert after[10] > before_attrs[10] and after[11] > before_attrs[11], "Tao not increased"
        at_retry = len(c.received)
        err2 = len(c.errors)
        point_cast(c, 3015, *c.position, 2)
        c.drain(0.8)
        assert c.errors[err2:] == ["Game returned error 1306"]
        assert not auras(c.received[at_retry:], c.role), "CD recreate"
        c.drain(7)
        removed = any(
            k == 117 and struct.unpack_from("<II", p, 2) == (c.role, states[0]["instance"])
            for k, p in c.received[at:]
        )
        assert removed, "No natural expiry"
        final = attributes(c.received)
        assert (final[10], final[11]) == (before_attrs[10], before_attrs[11]), "Tao rollback failed"
        c.game.send(struct.pack("<HI", 1007, 0x5833 + a.rune))
        assert c.wait(1010)
        r["errors"] = [e for e in c.errors if e == "Game returned error 1306" or True]
        # only allow the expected CD error
        assert all(e == "Game returned error 1306" for e in c.errors), c.errors
        r["success"] = True
    except Exception as exc:
        r.update(error=str(exc), traceback=traceback.format_exc(), errors=c.errors if c else [])
    finally:
        if c:
            c.close()
        secrets.token_hex = old
        a.output.write_text(json.dumps(r, ensure_ascii=False, indent=2), encoding="utf-8")
    print(json.dumps({k: r[k] for k in ("success", "rune", "states", "extra_states", "error") if k in r}, ensure_ascii=True))
    return 0 if r["success"] else 1


if __name__ == "__main__":
    raise SystemExit(main())

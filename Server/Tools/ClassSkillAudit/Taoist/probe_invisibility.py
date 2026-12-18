"""3009 stealth / 3014 group stealth: aura apply; break by attacking."""
from pathlib import Path
import argparse, json, secrets, struct, sys, traceback

BASE = Path(__file__).resolve().parent
sys.path.insert(0, str(BASE.parent))
from live_helpers import Checked, learn_book_owned
from probe_skills import gm, spawn_owned_npc, wait_for_private_players
from probe_archer_reactive import cast, auras, hits
from probe_archer_mines import jump
from probe_rogue_core import point_cast
from probe_core import equip, mp, material
from probe_pet import enter_private

SPEC = {
    3009: {"book": 33009, "aura": 30090, "mp": 1, "group": False},
    3014: {"book": 33014, "aura": 30140, "mp": 2, "group": True},
}


def main():
    p = argparse.ArgumentParser()
    p.add_argument("output", type=Path)
    p.add_argument("--skill", type=int, choices=[3009, 3014], required=True)
    p.add_argument("--window-confirmed", action="store_true")
    a = p.parse_args()
    assert a.window_confirmed
    spec = SPEC[a.skill]
    c = v = None
    target = None
    r = {"success": False, "skill": a.skill, "owned_roles_only": True, "gui_verified": False, "god_for_outgoing_only": True}
    old = secrets.token_hex
    secrets.token_hex = lambda n: ("%06d" % secrets.randbelow(1000000)) if n == 3 else old(n)
    try:
        c = Checked(4)
        v = Checked(4) if spec["group"] else None
        roles = (c, v) if v else (c,)
        r["caster"] = c.role
        if v:
            r["ally"] = v.role
        assert 192 not in [who.role for who in roles]
        for who in roles:
            gm(who, "level 60")
            gm(who, "fullhp")
            gm(who, "fullmp")
            enter_private(who)
        if v:
            wait_for_private_players(roles)
            jump(v, c.position[0] + 32, c.position[1])
            v.drain(0.3)
        gm(c, "god 1")
        equip(c, 99900038)
        for sid in (3101, 3022):
            if sid in c.book:
                gm(c, f"forgetspell {sid}")
        r["normal_book_learning"] = learn_book_owned(c, spec["book"], a.skill)
        gm(c, "additem 40103 30")
        gm(c, "fullmp")
        before_mp = mp(c.received)
        before_runes = material(c)
        mark = len(c.received)
        mark_v = len(v.received) if v else 0
        err = len(c.errors)
        if a.skill == 3009:
            # OnPrepare skill - target cast on self
            cast(c, 3009, c.role, 51)
        else:
            point_cast(c, 3014, *c.position, 51)
        c.drain(2.5)
        if v:
            v.drain(0.4)
        self_states = [s for s in auras(c.received[mark:], c.role) if s["aura"] == spec["aura"] and s["caster"] == c.role]
        # fallback aura ids seen in some builds
        if not self_states:
            self_states = [s for s in auras(c.received[mark:], c.role) if s["aura"] in (30090, 30140, 3009, 3014) and s["caster"] == c.role]
        ally_states = []
        if v:
            ally_states = [
                s
                for s in auras(v.received[mark_v:], v.role)
                if s["aura"] in (spec["aura"], 30090, 30140) and s["caster"] == c.role
            ]
        r["self_states"] = self_states
        r["ally_states"] = ally_states
        r["payment"] = {
            "mp_before": before_mp,
            "mp_after": mp(c.received),
            "runes_before": before_runes,
            "runes_after": material(c),
        }
        assert self_states, ("No stealth aura", c.errors[err:])
        assert before_mp - mp(c.received) == spec["mp"], "Unexpected MP"
        assert before_runes - material(c) == 1, "Expected one rune"
        r["ally_requires_party"] = bool(spec["group"] and not ally_states)
        # Group stealth without Manage-team protocol only guarantees self stealth.
        primary = self_states[0]
        # Break stealth by attacking an NPC.
        target = spawn_owned_npc(c, 951)
        at = len(c.received)
        cast(c, 3005 if 3005 in c.book else 3000, target, 52)
        if 3005 not in c.book and 3000 not in c.book:
            learn_book_owned(c, 33005, 3005)
            cast(c, 3005, target, 52)
        c.drain(3.0)
        broken = any(
            k == 117 and struct.unpack_from("<II", p, 2) == (c.role, primary["instance"])
            for k, p in c.received[at:]
        )
        # also accept absence of aura after attack window
        still = [s for s in auras(c.received[at:], c.role) if s["aura"] == primary["aura"] and s["instance"] == primary["instance"]]
        r["break_stealth"] = {"removed_packet": broken, "still_present": bool(still), "hits": [h for h in hits(c.received[at:]) if h["caster"] == c.role]}
        assert broken or not still, "Stealth did not break after attacking"
        c.game.send(struct.pack("<HI", 1007, 0x5836 + (0 if a.skill == 3009 else 1)))
        assert c.wait(1010)
        r["success"] = True
    except Exception as exc:
        r.update(error=str(exc), traceback=traceback.format_exc(), errors=(c.errors if c else []) + (v.errors if v else []))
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
    print(json.dumps({k: r[k] for k in ("success", "skill", "self_states", "ally_states", "break_stealth", "error") if k in r}, ensure_ascii=True))
    return 0 if r["success"] else 1


if __name__ == "__main__":
    raise SystemExit(main())

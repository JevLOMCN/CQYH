"""3104 reconstruction: near-full remain poison explosion > aged remain explosion."""
from pathlib import Path
import argparse, json, secrets, struct, sys, time, traceback

BASE = Path(__file__).resolve().parent
sys.path.insert(0, str(BASE.parent))
from live_helpers import Checked, learn_owned
from probe_skills import gm, spawn_owned_npc, inventory
from probe_archer_reactive import cast, hits, auras
from probe_core import equip
from probe_pet import enter_private


def explode_once(c, wait_poison_s, serial_base):
    target = spawn_owned_npc(c, 5159)
    witness = spawn_owned_npc(c, 951)
    mark = len(c.received)
    gm(c, "additem 40004 1")
    cast(c, 3004, target, serial_base)
    c.drain(1.8)
    states = [s for s in auras(c.received[mark:], target) if s["caster"] == c.role]
    assert states, "Poison missing"
    if wait_poison_s > 0:
        c.drain(wait_poison_s)
    poison_after_wait = [s for s in auras(c.received[mark:], target) if s["caster"] == c.role]
    until = time.monotonic() + 25
    serial = serial_base + 1
    while target not in c.dead and time.monotonic() < until:
        cast(c, 3028, target, serial)
        serial += 1
        c.drain(3.2)
    boom = [
        h
        for h in hits(c.received[mark:])
        if h["caster"] == c.role and h["spell"] == 31040 and h["target"] == witness and h["delta"] < 0
    ]
    cd = [s for s in auras(c.received[mark:], c.role) if s["aura"] == 31040]
    # Remove leftover witnesses so the next sample cannot hit an old NPC.
    for oid in (target, witness):
        if oid not in c.dead:
            try:
                gm(c, f"kill {oid}")
            except Exception:
                pass
    c.drain(0.5)
    return {
        "target": target,
        "witness": witness,
        "poison_states": states,
        "poison_after_wait": poison_after_wait,
        "wait_poison_s": wait_poison_s,
        "dead": target in c.dead,
        "explosion_hits": boom,
        "event_cooldown": cd,
        "damage": abs(boom[0]["delta"]) if boom else 0,
        "fixtures": set(),
    }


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
        "skill": 3104,
        "owned_roles_only": True,
        "gui_verified": False,
        "formula": "flat_X1 * remain / duration (reconstruction)",
        "forced_kill_used_for_evidence": False,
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
        if 3101 in c.book:
            gm(c, f"forgetspell 3101")
        for sid in (3004, 3028, 3104):
            learn_owned(c, sid, 0)
        gm(c, "additem 40103 40")
        fresh = explode_once(c, 0.0, 1)
        fixtures |= fresh["fixtures"]
        assert fresh["explosion_hits"], "Fresh-poison kill missing 31040"
        r["fresh"] = {k: v for k, v in fresh.items() if k != "fixtures"}
        # Native event CD is 20s; wait past it before aged sample.
        c.drain(25.0)
        # Age ~10s of the 30s poison so flat X1 remains clearly lower but non-zero.
        aged = explode_once(c, 10.0, 40)
        fixtures |= aged["fixtures"]
        r["aged"] = {k: v for k, v in aged.items() if k != "fixtures"}
        assert aged["dead"], ("Aged target survived", r["aged"])
        assert aged["poison_after_wait"], ("Poison missing after age wait", r["aged"])
        assert aged["explosion_hits"], ("Aged-poison kill missing 31040", r["aged"])
        r["compare"] = {
            "fresh_damage": fresh["damage"],
            "aged_damage": aged["damage"],
            "aged_lower": aged["damage"] < fresh["damage"],
        }
        assert aged["damage"] < fresh["damage"], (
            "Aged remain did not reduce 31040 flat damage",
            r["compare"],
        )
        c.game.send(struct.pack("<HI", 1007, 0x5845))
        assert c.wait(1010)
        r["success"] = True
    except Exception as exc:
        r.update(error=str(exc), traceback=traceback.format_exc(), errors=c.errors if c else [])
    finally:
        if c:
            for obj in fixtures:
                if obj not in c.dead:
                    try:
                        gm(c, f"kill {obj}")
                    except Exception:
                        pass
            c.close()
        secrets.token_hex = old
        a.output.write_text(json.dumps(r, ensure_ascii=False, indent=2), encoding="utf-8")
    print(json.dumps({k: r.get(k) for k in ("success", "compare", "error")}, ensure_ascii=True))
    return 0 if r["success"] else 1


if __name__ == "__main__":
    raise SystemExit(main())

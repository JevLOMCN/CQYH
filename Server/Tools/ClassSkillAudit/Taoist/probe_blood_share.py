"""3008r2 Blood Beast: owner incoming damage is partially redirected to the pet."""
from pathlib import Path
import argparse, json, secrets, struct, sys, time, traceback

BASE = Path(__file__).resolve().parent
sys.path.insert(0, str(BASE.parent))
from live_helpers import Checked, learn_book_owned
from probe_skills import gm, wait_for_private_players
from probe_archer_reactive import cast, hits
from probe_archer_mines import jump
from probe_rogue_core import point_cast
from probe_rogue_sacrifice import hp
from probe_core import equip
from probe_pet import enter_private


def main():
    p = argparse.ArgumentParser()
    p.add_argument("output", type=Path)
    p.add_argument("--window-confirmed", action="store_true")
    a = p.parse_args()
    assert a.window_confirmed
    owner = attacker = None
    r = {
        "success": False,
        "skill": 3008,
        "rune": 2,
        "owned_roles_only": True,
        "gui_verified": False,
        "share_rate_from_ws_x1": True,
    }
    old = secrets.token_hex
    secrets.token_hex = lambda n: ("%06d" % secrets.randbelow(1000000)) if n == 3 else old(n)
    try:
        owner = Checked(4)
        attacker = Checked(4)
        r.update(owner=owner.role, attacker=attacker.role)
        assert 192 not in (owner.role, attacker.role)
        for who in (owner, attacker):
            gm(who, "level 60")
            gm(who, "fullhp")
            gm(who, "fullmp")
            gm(who, "pk 3")
            enter_private(who)
        wait_for_private_players((owner, attacker))
        jump(attacker, owner.position[0] + 32, owner.position[1])
        attacker.drain(0.3)
        equip(owner, 99900038)
        equip(attacker, 99900038)
        learn_book_owned(owner, 33008, 3008)
        gm(owner, "equiprune 3008 2")
        assert owner.book[3008]["rune"] == 2
        learn_book_owned(attacker, 33005, 3005)
        gm(owner, "additem 40103 30")
        gm(attacker, "additem 40103 40")
        gm(owner, "fullmp")
        point_cast(owner, 3008, *owner.position, 1)
        owner.drain(3.0)
        pets = [
            o
            for o, n in owner.npcs.items()
            if n.get("template") == 9300 and o in owner.actors and o not in owner.dead
        ]
        assert len(pets) == 1, ("Expected Blood Beast 9300", pets)
        pet = pets[0]
        r["pet"] = pet
        pet_max = owner.npcs[pet].get("max_hp")
        gm(owner, "fullhp")
        owner.drain(0.3)
        before_owner = hp(owner)
        mark = len(owner.received)
        serial = 1
        until = time.monotonic() + 40
        owner_hits = []
        while time.monotonic() < until and (not owner_hits or abs(min(h["delta"] for h in owner_hits)) < 20):
            cast(attacker, 3005, owner.role, serial)
            serial += 1
            attacker.drain(1.2)
            owner.drain(0.2)
            owner_hits = [
                h
                for h in hits(owner.received[mark:])
                if h["caster"] == attacker.role and h["target"] == owner.role and h["delta"] < 0
            ]
            if serial % 8 == 0:
                gm(attacker, "fullmp")
                gm(attacker, "additem 40103 10")
        after_owner = hp(owner)
        # Pet HP packet (78) for shared DirectlyHpChange.
        pet_hp_packets = [
            struct.unpack_from("<ii", p, 6)
            for k, p in owner.received[mark:]
            if k == 78 and struct.unpack_from("<I", p, 2)[0] == pet
        ]
        r["owner_hits"] = owner_hits
        r["owner_hp"] = {"before": before_owner, "after": after_owner}
        r["pet_hp_packets"] = pet_hp_packets[:12]
        r["pet_max_hp"] = pet_max
        assert owner_hits, "Attacker never damaged blood-beast owner"
        assert pet_hp_packets, "No Blood Beast HP updates while owner was hit"
        # At least one packet should show pet below max after share.
        assert any(cur < (pet_max or mx) for cur, mx in pet_hp_packets), (
            "Blood Beast HP never dropped during share",
            pet_hp_packets[:5],
        )
        owner.game.send(struct.pack("<HI", 1007, 0x5844))
        assert owner.wait(1010)
        r["success"] = True
    except Exception as exc:
        r.update(
            error=str(exc),
            traceback=traceback.format_exc(),
            errors=(owner.errors if owner else []) + (attacker.errors if attacker else []),
        )
    finally:
        for who in (owner, attacker):
            if who:
                who.close()
        secrets.token_hex = old
        a.output.write_text(json.dumps(r, ensure_ascii=False, indent=2), encoding="utf-8")
    print(json.dumps({k: r.get(k) for k in ("success", "owner_hits", "pet_hp_packets", "error")}, ensure_ascii=True))
    return 0 if r["success"] else 1


if __name__ == "__main__":
    raise SystemExit(main())

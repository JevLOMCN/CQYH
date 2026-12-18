"""3024r1 Phantom: recast within 8 grids swaps owner and moon coordinates."""
from pathlib import Path
import argparse, json, secrets, struct, sys, time, traceback

BASE = Path(__file__).resolve().parent
sys.path.insert(0, str(BASE.parent))
from live_helpers import Checked, learn_book_owned
from probe_skills import gm
from probe_archer_mines import jump
from probe_rogue_core import point_cast
from probe_core import equip, material, mp
from probe_pet import enter_private


def main():
    p = argparse.ArgumentParser()
    p.add_argument("output", type=Path)
    p.add_argument("--window-confirmed", action="store_true")
    a = p.parse_args()
    assert a.window_confirmed
    c = None
    r = {
        "success": False,
        "skill": 3024,
        "rune": 1,
        "owned_roles_only": True,
        "gui_verified": False,
        "spirit_form_gui_pending": True,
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
        equip(c, 99900003)
        r["normal_book_learning"] = learn_book_owned(c, 33017, 3024)
        gm(c, "equiprune 3024 1")
        assert c.book[3024]["rune"] == 1
        gm(c, "additem 40103 30")
        gm(c, "fullmp")
        point_cast(c, 3024, *c.position, 1)
        c.drain(2.5)
        pets = [
            o
            for o, n in c.npcs.items()
            if n.get("template") == 2482 and o in c.actors and o not in c.dead
        ]
        assert len(pets) == 1, ("Expected Phantom 2482", pets, c.npcs)
        pet = pets[0]
        owner_before = c.position
        pet_before = c.actors[pet]
        # Stay inside C# 8-grid swap window (8*32=256).
        dest = (owner_before[0] + 128, owner_before[1])
        jump(c, *dest)
        c.drain(1.0)
        assert c.position != owner_before, "Owner did not relocate before swap"
        assert pet in c.actors
        pre_swap_owner = c.position
        pre_swap_pet = c.actors[pet]
        before_runes = material(c)
        before_mp = mp(c.received)
        err = len(c.errors)
        point_cast(c, 3024, *c.position, 2)
        c.drain(1.5)
        notices = [e for e in c.errors[err:] if e == "Game returned error 9473"]
        business = [e for e in c.errors[err:] if e != "Game returned error 9473"]
        r["pet_success_notifications"] = notices
        assert not business, business
        # Swap still pays the normal cast cost; only the long summon CD is waived.
        # MP may still debit on recast; record only.
        owner_after = c.position
        pet_after = c.actors.get(pet)
        still = [
            o
            for o, n in c.npcs.items()
            if n.get("template") == 2482 and o in c.actors and o not in c.dead
        ]
        r["swap"] = {
            "owner_before": owner_before,
            "pet_before": pet_before,
            "pre_swap_owner": pre_swap_owner,
            "pre_swap_pet": pre_swap_pet,
            "owner_after": owner_after,
            "pet_after": pet_after,
            "mp_before": before_mp,
            "mp_after": mp(c.received),
            "pets_after": still,
        }
        assert len(still) == 1 and still[0] == pet, "Swap must keep the same Phantom"
        assert owner_after == pre_swap_pet, ("Owner did not take pet coordinates", r["swap"])
        assert pet_after == pre_swap_owner, ("Pet did not take owner coordinates", r["swap"])
        c.game.send(struct.pack("<HI", 1007, 0x5843))
        assert c.wait(1010)
        r["success"] = True
    except Exception as exc:
        r.update(error=str(exc), traceback=traceback.format_exc(), errors=c.errors if c else [])
    finally:
        if c:
            c.close()
        secrets.token_hex = old
        a.output.write_text(json.dumps(r, ensure_ascii=False, indent=2), encoding="utf-8")
    print(json.dumps({k: r.get(k) for k in ("success", "swap", "error")}, ensure_ascii=True))
    return 0 if r["success"] else 1


if __name__ == "__main__":
    raise SystemExit(main())

"""3104: foreign-owner poison on a kill must not explode for the killer."""
from pathlib import Path
import argparse, json, secrets, struct, sys, time, traceback

BASE = Path(__file__).resolve().parent
sys.path.insert(0, str(BASE.parent))
from live_helpers import Checked, learn_owned, learn_book_owned
from probe_skills import gm, spawn_owned_npc, wait_for_private_players
from probe_archer_reactive import cast, hits, auras
from probe_archer_mines import jump
from probe_core import equip
from probe_pet import enter_private


def main():
    p = argparse.ArgumentParser()
    p.add_argument("output", type=Path)
    p.add_argument("--window-confirmed", action="store_true")
    a = p.parse_args()
    assert a.window_confirmed
    poisoner = killer = None
    fixtures = set()
    r = {
        "success": False,
        "owned_roles_only": True,
        "gui_verified": False,
        "forced_kill_used_for_evidence": False,
    }
    old = secrets.token_hex
    secrets.token_hex = lambda n: ("%06d" % secrets.randbelow(1000000)) if n == 3 else old(n)
    try:
        poisoner = Checked(4)
        killer = Checked(4)
        r.update(poisoner=poisoner.role, killer=killer.role)
        assert 192 not in (poisoner.role, killer.role)
        for who in (poisoner, killer):
            gm(who, "level 60")
            gm(who, "fullhp")
            gm(who, "fullmp")
            gm(who, "pk 3")
            enter_private(who)
        wait_for_private_players((poisoner, killer))
        jump(killer, poisoner.position[0] + 32, poisoner.position[1])
        killer.drain(0.3)
        equip(poisoner, 99900038)
        equip(killer, 99900038)
        for who in (poisoner, killer):
            if 3101 in who.book:
                gm(who, f"forgetspell 3101")
        learn_book_owned(poisoner, 33004, 3004)
        learn_owned(poisoner, 3028, 0)
        learn_book_owned(killer, 33004, 3004)
        learn_owned(killer, 3028, 0)
        learn_owned(killer, 3104, 0)
        gm(poisoner, "additem 40004 2")
        gm(poisoner, "additem 40103 30")
        gm(killer, "additem 40103 30")
        target = spawn_owned_npc(poisoner, 5159)
        fixtures.add(target)
        witness = spawn_owned_npc(poisoner, 951)
        fixtures.add(witness)
        # Poisoner applies poison; killer does NOT own that poison.
        mark_p = len(poisoner.received)
        cast(poisoner, 3004, target, 1)
        poisoner.drain(1.8)
        killer.drain(0.2)
        states = [s for s in auras(poisoner.received[mark_p:], target) if s["caster"] == poisoner.role]
        assert states, "Foreign poison not applied"
        r["foreign_poison_states"] = states
        # Killer finishes the target with 3028; must not fire 31040.
        mark_k = len(killer.received)
        until = time.monotonic() + 30
        serial = 2
        while target not in killer.dead and target not in poisoner.dead and time.monotonic() < until:
            cast(killer, 3028, target, serial)
            serial += 1
            killer.drain(3.2)
            poisoner.drain(0.1)
        dead = target in killer.dead or target in poisoner.dead
        explosions = [h for h in hits(killer.received[mark_k:]) if h["spell"] == 31040]
        also_p = [h for h in hits(poisoner.received[mark_p:]) if h["spell"] == 31040 and h["caster"] == killer.role]
        r["kill"] = {
            "dead": dead,
            "killer_explosions": explosions,
            "poisoner_view_killer_explosions": also_p,
        }
        assert dead, "Target did not die under foreign-poison fixture"
        assert not explosions and not also_p, "Foreign-owner poison incorrectly triggered 3104 explosion"
        killer.game.send(struct.pack("<HI", 1007, 0x5841))
        assert killer.wait(1010)
        r["success"] = True
    except Exception as exc:
        r.update(
            error=str(exc),
            traceback=traceback.format_exc(),
            errors=(poisoner.errors if poisoner else []) + (killer.errors if killer else []),
        )
    finally:
        for who in (poisoner, killer):
            if not who:
                continue
            for obj in list(fixtures):
                if obj not in getattr(who, "dead", ()):
                    try:
                        gm(who, f"kill {obj}")
                    except Exception:
                        pass
            who.close()
        secrets.token_hex = old
        a.output.write_text(json.dumps(r, ensure_ascii=False, indent=2), encoding="utf-8")
    print(json.dumps({k: r[k] for k in ("success", "kill", "error") if k in r}, ensure_ascii=True))
    return 0 if r["success"] else 1


if __name__ == "__main__":
    raise SystemExit(main())

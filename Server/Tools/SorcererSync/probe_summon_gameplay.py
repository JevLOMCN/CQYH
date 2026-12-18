"""Actual WS gameplay acceptance using disposable accounts and exact fixtures.

No cooldown overrides, direct HP writes, direct summon calls or death commands
are used to satisfy assertions. GM only prepares owned roles/runes and creates
tracked native NPC fixtures in an empty area. Cleanup may kill those exact NPCs.
"""
from pathlib import Path
import argparse, json, secrets, struct, sys, time


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--runtime', type=Path, default=Path(r'D:\1.05\server-runtime-ws'))
    parser.add_argument('--case', choices=('passive', 'base', 'rune2', 'rune3', 'cooldown'), required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    sys.path.insert(0, str(args.runtime))
    from probe_ws_functional_chain import Client
    from probe_ws_basics import gm

    original_hex = secrets.token_hex
    secrets.token_hex = lambda n: ('%06d' % secrets.randbelow(1000000)) if n == 3 else original_hex(n)

    class Tracked(Client):
        def __init__(self):
            self.actors = {}; self.templates = {}; self.gone = {}; self.dead = set()
            self.spawned_at = {}; self.trace = []; self.fixtures = set(); self.serial = 0
            self.bound = None
            super().__init__('sg')

        def track(self, kind, packet):
            super().track(kind, packet)
            now = time.monotonic()
            if kind == 60:
                oid = struct.unpack_from('<I', packet, 3)[0]
                self.actors[oid] = struct.unpack_from('<HH', packet, 8)
                self.gone.pop(oid, None)
                if oid == self.role: self.position = self.actors[oid]
            elif kind == 41:
                self.actors.clear(); self.templates.clear(); self.dead.clear()
            elif kind in (65, 66):
                oid = struct.unpack_from('<I', packet, 2)[0]
                self.templates[oid] = struct.unpack_from('<H', packet, 6)[0]
                if self.templates[oid] in (2486, 2487, 2488, 2489): self.spawned_at.setdefault(oid, now)
            elif kind in (46, 47, 48):
                oid = struct.unpack_from('<I', packet, 2)[0]
                self.actors[oid] = struct.unpack_from('<HH', packet, 7 if kind == 48 else 8)
                if oid == self.role: self.position = self.actors[oid]
            elif kind == 55: self.dead.add(struct.unpack_from('<I', packet, 2)[0])
            elif kind == 56: self.dead.discard(struct.unpack_from('<I', packet, 2)[0])
            elif kind == 62:
                oid = struct.unpack_from('<I', packet, 2)[0]
                self.actors.pop(oid, None); self.gone[oid] = now
            elif kind == 63:
                for offset in range(4, len(packet), 4):
                    oid = struct.unpack_from('<I', packet, offset)[0]
                    self.actors.pop(oid, None); self.gone[oid] = now
            if kind in (55, 56, 62, 63, 65, 66, 94, 95, 96, 97, 100, 101, 109):
                self.trace.append({'t': now, 'id': kind, 'hex': packet.hex()})

        def souls(self):
            return {oid for oid, template in self.templates.items()
                    if template in (2486, 2487, 2488, 2489) and oid in self.actors and oid not in self.dead}

        def safe(self):
            allowed = self.fixtures | self.souls() | {self.role}
            foreign = {oid: pos for oid, pos in self.actors.items()
                       if oid not in allowed and oid not in self.dead
                       and max(abs(pos[0] - self.position[0]), abs(pos[1] - self.position[1]))
                       <= (32 if oid >> 28 == 0 else 5) * 32}
            assert not foreign, 'Non-owned actor inside conservative combat exclusion area: ' + repr(foreign)

        def bind(self, spell):
            mark = len(self.received)
            self.game.send(struct.pack('<HBH', 39, 8, spell)); self.drain(.7)
            acknowledged = any(k == 100 and p[2] == 8 and struct.unpack_from('<H', p, 3)[0] == spell
                               for k, p in self.received[mark:])
            # Native EquipSpell short-circuits unchanged slots without a reply.
            assert acknowledged or (spell == 0 and self.bound in (None, 0)), 'Missing real shortcut acknowledgement'
            self.bound = spell

        def rune(self, rune):
            gm(self, f'equiprune 3203 {rune}'); self.bind(3203)
            assert any(k == 100 and p[2] == 8 and struct.unpack_from('<H', p, 3)[0] == 3203 and p[5] == rune
                       for k, p in self.received[-32:]), 'Actual rune/shortcut mismatch'

        def cast(self, spell, target=None, delay=1.4):
            self.safe(); self.serial = (self.serial + 1) & 255
            target = self.role if target is None else target
            pos = self.actors.get(target, self.position)
            self.game.send(struct.pack('<HHBBIHHH', 34, spell, self.serial, 1, target, *pos, 0))
            self.drain(delay)

        def fixture(self, template=5218):
            self.safe(); before = set(self.actors)
            gm(self, f'summonnpc {template}'); self.drain(.7)
            fresh = {oid for oid in self.actors if oid not in before and self.templates.get(oid) == template}
            assert len(fresh) == 1, 'No exact owned native NPC fixture appeared'
            oid = fresh.pop(); self.fixtures.add(oid)
            return oid

        def kill(self):
            oid = self.fixture(); mark = len(self.received)
            deadline = time.monotonic() + 35
            while oid not in self.dead and time.monotonic() < deadline:
                self.cast(3201, oid, delay=1.8)
            assert oid in self.dead, 'Normal native attack did not kill the owned NPC fixture'
            assert any(k == 97 and struct.unpack_from('<I', p, 13)[0] == oid and struct.unpack_from('<i', p, 17)[0] < 0
                       for k, p in self.received[mark:]), 'No actual damaging bullet for the fixture kill'
            self.drain(.2)
            gm(self, 'fullmp'); gm(self, 'fullhp')
            return oid

    client = None
    result = {'case': args.case, 'reconstructed_balance': True, 'gui_observed': False,
              'no_cooldown_override': True, 'no_direct_hp_or_summon_calls': True}
    started = time.monotonic()
    try:
        client = Tracked(); result['role'] = client.role
        gm(client, 'level 60'); gm(client, 'fullhp'); gm(client, 'fullmp'); gm(client, 'pk 3')
        client.game.send(struct.pack('<HI', 10, client.role))
        assert client.wait(1009, seconds=20); assert client.wait(1004); client.enter()
        gm(client, 'learnspell 3203 0'); gm(client, 'learnspell 3216 0')
        # A level60 role can legitimately use the native level3 attack. Prepare
        # that skill rather than shortening cooldowns or altering target HP.
        gm(client, 'forgetspell 3201'); gm(client, 'learnspell 3201 3')
        result['fixture_attack'] = {'spell': 3201, 'level': 3}
        # Native jump_table.lh defines sncs1 = scene174/Mir_In01, and its SCN
        # has zero authored NPCs. Use its normal map-load handshake rather than
        # fighting beside wandering non-owned actors in the starter village.
        mark = len(client.received); gm(client, 'jump sncs1')
        assert any(k == 41 for k, _ in client.received[mark:]) or client.wait(41, seconds=15), 'Native test-map travel did not start'
        client.game.send(struct.pack('<HH', 642, 0)); assert client.wait(39, seconds=15)
        assert client.scene == 174, 'Wrong native test map'
        client.drain(1.5); client.safe()
        result['scene'] = client.scene
        result['position'] = client.position
        if args.case == 'passive':
            client.rune(1); client.bind(0)
            client.kill(); assert not client.souls(), 'Unequipped skill triggered a soul'
            result['unequipped_kill_no_spawn'] = True
            client.bind(3203); client.kill(); assert len(client.souls()) == 1
            first = next(iter(client.souls())); first_time = client.spawned_at[first]
            client.kill(); assert client.souls() == {first}, 'Rune1 interval was bypassed'
            result['rune1_immediate_kill_deferred'] = True
            for count in (2, 3):
                newest = max(client.spawned_at[oid] for oid in client.souls())
                client.drain(max(0, newest + 10.2 - time.monotonic()))
                client.kill(); assert len(client.souls()) == count, f'Guaranteed passive did not reach {count} souls'
            three = client.souls(); result['three_live_souls'] = sorted(three)
            last_passive_at = max(client.spawned_at[oid] for oid in three)
            mark = len(client.received); client.cast(3203, delay=2)
            assert any(k == 94 and struct.unpack_from('<I', p, 2)[0] == client.role
                       and struct.unpack_from('<H', p, 6)[0] == 3203 for k, p in client.received[mark:]), 'Fourth active cast was not actually prepared'
            # An older soul may naturally expire during the observation window;
            # rejection forbids a new/replacement entity, not normal expiry.
            assert client.souls() <= three, 'Active fourth cast exceeded or replaced the three-soul cap'
            result['fourth_active_rejected_without_replacement'] = True
            result['three_souls_reached_seconds'] = round(time.monotonic() - first_time, 2)
            client.bind(0); client.drain(1); assert not client.souls(), 'Removing shortcut left souls alive'
            client.bind(3203); client.kill()
            # Killing with ordinary gear may itself take longer than the
            # remaining interval. Only an early spawn is evidence of a reset.
            assert all(client.spawned_at[oid] >= last_passive_at + 9.8 for oid in client.souls()), 'Rebinding reset the rune1 passive interval'
            result['rebind_spawn_intervals_seconds'] = [round(client.spawned_at[oid] - last_passive_at, 2)
                                                        for oid in client.souls()]
            result['unequip_cleanup_and_rebind_interval'] = True
        elif args.case == 'cooldown':
            client.rune(1); client.kill(); assert len(client.souls()) == 1
            client.game.send(struct.pack('<HI', 10, client.role))
            assert client.wait(1009, seconds=20); assert client.wait(1004)
            client.actors.clear(); client.templates.clear(); client.dead.clear(); client.received.clear()
            client.enter()
            timer = [struct.unpack_from('<i', p, 6)[0] for k, p in client.received
                     if k == 109 and struct.unpack_from('<I', p, 2)[0] == (5 << 24) + 3203]
            assert timer and 0 < max(timer) <= 10000, 'Native passive cooldown was not restored after save/reentry'
            assert not client.souls(), 'Old soul survived owner logout'
            result['saved_event_cooldown_remaining_ms'] = max(timer)
            result['native_save_reentry_preserves_interval'] = True
        elif args.case == 'base':
            client.rune(0)
            kills = 0
            while not client.souls() and kills < 64:
                client.kill(); kills += 1
            assert client.souls(), 'No base passive spawn after 64 genuine fixture kills'
            assert len(client.souls()) <= 3
            result['base_passive_kills_until_spawn'] = kills
        elif args.case == 'rune2':
            client.rune(2); at = time.monotonic(); client.cast(3203, delay=2)
            assert len(client.souls()) == 1
            oid = next(iter(client.souls())); assert client.templates[oid] == 2488
            client.drain(max(0, at + 33 - time.monotonic()))
            assert oid in client.souls(), 'Extended-lifetime soul expired at base30s'
            result['survives_base_lifetime'] = True
            client.drain(max(0, at + 63 - time.monotonic()))
            assert oid in client.gone, 'Extended-lifetime soul did not expire'
            duration = client.gone[oid] - at; assert 58 <= duration <= 63
            result['actual_lifetime_seconds'] = round(duration, 2)
        else:
            client.rune(3); client.cast(3203, delay=2); assert len(client.souls()) == 1
            oid = next(iter(client.souls())); assert client.templates[oid] == 2489
            primary = client.fixture(2485); secondary = client.fixture(2485)
            result['explosion_source'] = oid
            result['explosion_target_positions'] = {str(target): client.actors[target]
                                                     for target in (primary, secondary)}
            mark = len(client.received); client.cast(3216, primary, delay=2); client.drain(5)
            hits = []
            for kind, packet in client.received[mark:]:
                if kind != 97: continue
                caster = struct.unpack_from('<I', packet, 2)[0]
                spell = struct.unpack_from('<H', packet, 6)[0]
                target = struct.unpack_from('<I', packet, 13)[0]
                delta = struct.unpack_from('<i', packet, 17)[0]
                if caster == oid and delta < 0: hits.append({'spell': spell, 'target': target, 'delta': delta})
            assert any(h['spell'] == 32035 and h['target'] == primary for h in hits), 'No real initial soul hit'
            assert any(h['spell'] == 32033 and h['target'] == secondary for h in hits), 'No actual secondary explosion damage'
            assert not any(h['target'] == client.role for h in hits), 'Explosion damaged its owner'
            assert oid in client.gone, 'Exploding soul was not consumed'
            result.update(actual_hits=hits, explosion_consumed_soul=True)
        result['success'] = True
    except Exception as error:
        result.update(success=False, error=str(error), exception=type(error).__name__)
    finally:
        if client:
            # Disable the passive before cleaning up exact, tracked test fixtures.
            try:
                client.bind(0)
                for oid in client.fixtures - client.dead:
                    if oid in client.actors: gm(client, f'kill {oid}')
            except Exception as error: result['cleanup_error'] = str(error)
            result['errors'] = client.errors
            result['trace'] = client.trace
            client.close()
        secrets.token_hex = original_hex
        result['elapsed_seconds'] = round(time.monotonic() - started, 2)
        args.output.write_text(json.dumps(result, indent=2), encoding='utf8')
    print(json.dumps({k: v for k, v in result.items() if k != 'trace'}), flush=True)
    return 0 if result.get('success') and not result.get('cleanup_error') else 1


if __name__ == '__main__':
    raise SystemExit(main())

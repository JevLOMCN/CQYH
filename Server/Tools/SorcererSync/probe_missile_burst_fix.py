"""WS probe: sorcerer 妖术弹 invalid-target stop, MP=0, auto-skill yield."""
from pathlib import Path
import json, secrets, struct, sys, time
sys.path.insert(0, r'D:\1.05\server-runtime-ws')
from probe_ws_functional_chain import Client
from probe_ws_basics import gm

def cast_ex(c, spell, target, serial, x=None, y=None, z=0):
    if x is None or y is None:
        pos = None
        if hasattr(c, 'actors') and target in getattr(c, 'actors', {}):
            pos = c.actors[target]
        elif target and target in getattr(c, 'npcs', {}):
            pos = (c.npcs[target]['x'], c.npcs[target]['y'])
        else:
            pos = c.position
        x, y = pos[0], pos[1]
    # Match SorcererSync combat probes: WS34 cast_spell_ex.
    payload = struct.pack('<HHBBIHHH', 34, spell, serial & 255, 1, target or 0, int(x), int(y), int(z or 0))
    c.game.send(payload)

def mp_now(c):
    for k, p in reversed(c.received):
        if k == 79 and len(p) >= 6:
            return struct.unpack_from('<i', p, 2)[0]
    return None

def errors(c, mark):
    out = []
    for k, p in c.received[mark:]:
        if k == 88 and len(p) >= 10:  # common error notify shape
            code = struct.unpack_from('<i', p, 2)[0]
            p1 = struct.unpack_from('<i', p, 6)[0] if len(p) >= 10 else 0
            out.append({'code': code, 'p1': p1, 'hex': p.hex()})
        elif k in (7, 8) and len(p) >= 6:
            out.append({'kind': k, 'hex': p.hex()})
    return out

def cast_starts(c, mark, spell, role):
    hits = []
    for k, p in c.received[mark:]:
        if k == 94 and len(p) >= 8 and struct.unpack_from('<I', p, 2)[0] == role and struct.unpack_from('<H', p, 6)[0] == spell:
            hits.append(p.hex())
        if k in (95, 96) and len(p) >= 10 and struct.unpack_from('<I', p, 4)[0] == role and struct.unpack_from('<H', p, 8)[0] == spell:
            hits.append(p.hex())
    return hits

def cast_overs(c, mark, spell):
    overs = []
    for k, p in c.received[mark:]:
        # g2c_cast_over / WS equivalent often 98/99; keep hex evidence either way
        if k in (98, 99, 105) and len(p) >= 4:
            if struct.unpack_from('<H', p, 2)[0] == spell:
                overs.append({'kind': k, 'hex': p.hex()})
    return overs

def settings(c, mask):
    c.game.send(struct.pack('<HHBI', 137, 9, 103, mask))

def main():
    output = Path(sys.argv[1])
    result = {
        'success': False,
        'gui_verified': False,
        'role_protected': True,
        'tests': {}
    }
    original = secrets.token_hex
    secrets.token_hex = lambda n: ('%06d' % secrets.randbelow(1000000)) if n == 3 else original(n)
    c = None
    try:
        c = Client('au', class_id=6)
        result['role'] = c.role
        assert c.role != 192, 'must not use protected role 192'
        for cmd in ('level 45', 'fullhp', 'fullmp', 'learnspell 3200 0', 'learnspell 3201 3', 'learnspell 3217 1',
                    'learnspell 3213 0', 'learnspell 3202 0'):
            gm(c, cmd)
        c.game.send(struct.pack('<HI', 10, c.role)); assert c.wait(1009, 20); assert c.wait(1004); c.enter()
        mark = len(c.received); gm(c, 'jump sncs1')
        assert any(k == 41 for k, p in c.received[mark:]) or c.wait(41)
        c.game.send(struct.pack('<HH', 642, 0)); assert c.wait(39)

        # --- MP=0 for 3201 ---
        def summon_target(template=2485):
            before = set(c.npcs)
            gm(c, f'summonnpc {template}'); c.drain(1.5)
            fresh = [oid for oid, n in c.npcs.items() if oid not in before and n.get('template') == template]
            if not fresh:
                c.drain(1.5)
                fresh = [oid for oid, n in c.npcs.items() if oid not in before and n.get('template') == template]
            return fresh
        fresh = summon_target(2485) or summon_target(5218)
        assert fresh, f'missing npc fixture scene={c.scene} npcs={len(c.npcs)}'
        target = fresh[0]
        result['target_template'] = c.npcs[target].get('template')
        c.game.send(struct.pack('<HI', 31, target)); c.drain(0.2)
        gm(c, 'fullmp'); c.drain(0.3)
        mp0 = mp_now(c)
        mark = len(c.received)
        for i in range(5):
            cast_ex(c, 3201, target, 10 + i)
            c.drain(0.35)
        mp1 = mp_now(c)
        starts = cast_starts(c, mark, 3201, c.role)
        result['tests']['mp0'] = {
            'mp_before': mp0,
            'mp_after': mp1,
            'delta': None if mp0 is None or mp1 is None else mp1 - mp0,
            'cast_starts': len(starts),
            'pass': mp0 is not None and mp1 is not None and mp1 >= mp0 and len(starts) >= 1
        }
        assert result['tests']['mp0']['pass'], f'MP consumed or no cast: {result["tests"]["mp0"]}'

        # --- invalid / far target must stop continuous burst ---
        # Move far away then keep firing at stale target id/coords.
        point = c.npcs[target]
        mark = len(c.received)
        gm(c, 'jump 10 10')
        if any(k == 41 for k, p in c.received[mark:]):
            c.game.send(struct.pack('<HH', 642, 0)); c.wait(39, 5)
        c.drain(0.5)
        mark = len(c.received)
        far_starts = []
        far_errors = []
        far_overs = []
        for i in range(8):
            cast_ex(c, 3201, target, 40 + i, x=point['x'], y=point['y'])
            c.drain(0.25)
        far_starts = cast_starts(c, mark, 3201, c.role)
        far_errors = errors(c, mark)
        far_overs = cast_overs(c, mark, 3201)
        # Also try missing target id
        mark2 = len(c.received)
        for i in range(4):
            cast_ex(c, 3201, 0, 60 + i, x=point['x'] + 200, y=point['y'] + 200)
            c.drain(0.25)
        miss_starts = cast_starts(c, mark2, 3201, c.role)
        miss_errors = errors(c, mark2)
        miss_overs = cast_overs(c, mark2, 3201)
        # After invalid, a short idle window should not keep producing missile starts without new valid target.
        idle_mark = len(c.received)
        c.drain(2.0)
        idle_starts = cast_starts(c, idle_mark, 3201, c.role)
        result['tests']['invalid_stop'] = {
            'far_starts': len(far_starts),
            'far_errors': far_errors[:8],
            'far_cast_over': far_overs[:8],
            'miss_starts': len(miss_starts),
            'miss_errors': miss_errors[:8],
            'miss_cast_over': miss_overs[:8],
            'idle_extra_starts': len(idle_starts),
            'pass': len(idle_starts) == 0
        }
        assert result['tests']['invalid_stop']['pass'], f'continued empty swing: {result["tests"]["invalid_stop"]}'

        # --- assist autos outrank continuous 妖术弹 ---
        # Fresh target + only 3202 auto (10s interval). Do NOT pre-fire autos.
        # With assist checked, the first free window should cast 3202 before/among
        # deferred 3201 bursts instead of letting missiles starve assists.
        gm(c, f'jump {point["x"]} {point["y"]}'); c.drain(0.5)
        fresh = summon_target(2485) or summon_target(5218)
        assert fresh, 'second npc fixture missing'
        target = fresh[0]
        c.game.send(struct.pack('<HI', 31, target)); c.drain(0.2)
        settings(c, 0); c.drain(0.3)
        settings(c, 1 << 8)  # 3202 only
        c.drain(1.0)
        mark = len(c.received)
        seen = []
        for i in range(8):
            cast_ex(c, 3201, target, 80 + i)
            c.drain(0.75)
        c.drain(1.0)
        for k, p in c.received[mark:]:
            if k == 94 and len(p) >= 8 and struct.unpack_from('<I', p, 2)[0] == c.role:
                seen.append(struct.unpack_from('<H', p, 6)[0])
            if k in (95, 96) and len(p) >= 10 and struct.unpack_from('<I', p, 4)[0] == c.role:
                seen.append(struct.unpack_from('<H', p, 8)[0])
        auto_other = sum(1 for sp in seen if sp in (3202, 3218))
        missile = sum(1 for sp in seen if sp in (3201, 3200, 3217, 32010, 32011))
        # Auto must appear, and not only after all missiles: first auto index
        # should be before the last missile when both exist.
        first_auto = next((i for i, sp in enumerate(seen) if sp in (3202, 3218)), None)
        first_missile = next((i for i, sp in enumerate(seen) if sp in (3201, 3200, 3217)), None)
        result['tests']['auto_over_missile'] = {
            'seen': seen[:24],
            'missile_starts': missile,
            'auto_other_starts': auto_other,
            'first_auto_index': first_auto,
            'first_missile_index': first_missile,
            'pass': auto_other >= 1 and (first_auto is not None) and (
                first_missile is None or first_auto <= first_missile + 1)
        }
        settings(c, 0)
        assert result['tests']['auto_over_missile']['pass'], result['tests']['auto_over_missile']

        result['success'] = all(t.get('pass') for t in result['tests'].values())
        result['business_errors'] = [e for e in c.errors] if hasattr(c, 'errors') else []
    except Exception as e:
        result['error'] = f'{type(e).__name__}: {e}'
        result['success'] = False
    finally:
        if c is not None:
            try:
                c.close()
            except Exception as e:
                result['close_error'] = str(e)
        output.write_text(json.dumps(result, ensure_ascii=False, indent=2), encoding='utf-8')
        print(json.dumps(result, ensure_ascii=False, indent=2))
        raise SystemExit(0 if result.get('success') else 1)

if __name__ == '__main__':
    main()

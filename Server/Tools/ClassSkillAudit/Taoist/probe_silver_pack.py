"""WS verify 龙卫之乡银币包 (1370201) grants silver."""
from pathlib import Path
import argparse, json, struct, secrets, traceback, sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from probe_skills import Tracked, gm, inventory
from probe_ws_basics import balances

ap = argparse.ArgumentParser()
ap.add_argument('output', type=Path)
a = ap.parse_args()
r = {'success': False, 'gui_verified': False, 'owned_disposable_roles_only': True, 'item': 1370201, 'expected_silver': 50000}
original = secrets.token_hex
secrets.token_hex = lambda n: ('%06d' % secrets.randbelow(1000000)) if n == 3 else original(n)
c = None
try:
    c = Tracked(4)
    r['role'] = c.role
    gm(c, 'level 40')
    before = balances(c)
    gm(c, 'additem 1370201 1')
    item = next(x for x in inventory(c.received) if x['template'] == 1370201)
    c.game.send(struct.pack('<HBB', 45, item['container'], item['slot']))
    c.drain(1.5)
    after = balances(c)
    still = [x for x in inventory(c.received) if x['template'] == 1370201]
    delta = after[0] - before[0]
    r.update({'before': before, 'after': after, 'silver_delta': delta, 'consumed': len(still) == 0, 'item_slot': item})
    assert delta == 50000, ('silver delta', delta, before, after)
    assert len(still) == 0, ('item not consumed', still)
    r['success'] = True
except Exception as exc:
    r.update(error=str(exc), traceback=traceback.format_exc())
finally:
    if c:
        c.close()
    secrets.token_hex = original
    a.output.write_text(json.dumps(r, indent=2, ensure_ascii=False), encoding='utf-8')
    print(json.dumps(r, ensure_ascii=False))

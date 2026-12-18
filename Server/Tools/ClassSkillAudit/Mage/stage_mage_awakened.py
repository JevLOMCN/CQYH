"""Restore native mage awakening damage, retaining authored timings and balance.

Requires mage_skills.cpp and PUBLIC_INTEGRATION.patch before online testing.
Includes the independently confirmed2555 safety fix; no online file writes.
"""
from pathlib import Path
import hashlib, json, sys
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from catalog import ROOT
from native_config import Modifiers, read_table, write_table

def main():
    setting = ROOT/'setting'
    out = HERE/'awakened-candidate'
    out.mkdir(exist_ok=True)
    tree = Modifiers(setting/'modifier_tree.mdf')
    h, rs, enc = read_table(setting/'spell.txt')
    changes = []
    for row in rs:
        if len(row) < len(h):
            continue
        sid = row[h.index('SpellCommonAttribute.ID')]
        values = {}
        if sid in ('2552', '2553'):
            assert all(row[h.index('SpellCommonAttribute.OnExCast'+str(i))] == '0' for i in range(1, 4)), 'Baseline changed; review required'
            damage = tree.node(1, 1, (0, (1, 'X1'), 0), 'Mage_Awakened')
            values = dict(OnExCast1=103, BeforeEffect=damage,
                          HardTime=2000, HardTimeAffectedByCharLevel=0)
            if sid == '2553':
                values.update(OnExCast2=103, OnExCast3=103)
        elif sid == '2555':
            for field, expected in [('OnPrepare', '12800'), ('BeforeEffect', '7430')]:
                old = row[h.index('SpellCommonAttribute.'+field)]
                assert old in ('0', expected), '2555 baseline changed; review required'
                if old != '0':
                    values[field] = 0
        for key, value in values.items():
            i = h.index('SpellCommonAttribute.'+key)
            changes.append(dict(id=sid, rune=row[h.index('SpellCommonAttribute.RuneSlotID')],
                                field=key, old=row[i], new=str(value)))
            row[i] = str(value)
    assert {c['id'] for c in changes} >= {'2552', '2553'}
    write_table(out/'spell.txt', h, rs, enc)
    tree.write(out/'modifier_tree.mdf')
    manifest = dict(input_hashes={n: hashlib.sha256((setting/n).read_bytes()).hexdigest()
                                 for n in ['spell.txt', 'spell_var.txt', 'modifier_tree.mdf']},
                    changes=changes, nodes=tree.added, gui_verified=False, ws_verified=False,
                    requires_public_integration=True,
                    basis='2552 C# has one AoE impact;2553 has three impacts at3:1:1. Retain original native WS1250ms thunder and550/738/1790ms meteor timing, native X1=.8/.9 first impact rather than C#2.5/3.0, native300000ms cooldowns. Mage private bullet hook scales meteor followups1/3, reconstructed native balance .9/.3/.3. HardTime2000ms bounds original final1790ms without level shortening. Original hostile20target/range/obstacle/resource/learning restrictions preserved. Missing reference child trap of2552 is not guessed; core AoE restored only.2555 safety quarantine only.')
    (out/'manifest.json').write_text(json.dumps(manifest, indent=2), encoding='utf-8')
    print(out)

if __name__ == '__main__':
    main()

"""Quarantine confirmed foreign-type 2555 hooks, retaining all other cells.

This is a safety prerequisite, not restoration/acceptance of Oracle Light.
No MDF edit or new node allocation is needed. Regenerate against latest baseline.
"""
from pathlib import Path
import hashlib, json, struct, sys
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from catalog import ROOT
from native_config import read_table, write_table

def main():
    setting = ROOT/'setting'
    out = HERE/'safety-candidate'
    out.mkdir(exist_ok=True)
    h, rs, enc = read_table(setting/'spell.txt')
    original = [r[:] for r in rs]
    blob = (setting/'modifier_tree.mdf').read_bytes()
    changes = []
    for row in rs:
        if len(row) < len(h) or row[h.index('SpellCommonAttribute.ID')] != '2555':
            continue
        for field, bad, kind in [('OnPrepare', 12800, 1), ('BeforeEffect', 7430, 0)]:
            i = h.index('SpellCommonAttribute.'+field)
            old = int(row[i] or 0)
            if not old:
                continue
            assert old == bad, ('baseline changed; review required', field, old)
            assert struct.unpack_from('<i', blob, 12+bad*3236)[0] == kind
            row[i] = '0'
            changes.append(dict(id=2555, rune=row[h.index('SpellCommonAttribute.RuneSlotID')],
                                field=field, old=old, new=0, actual_kind=kind))
    assert changes, 'No confirmed bad references remain; do not deploy an empty patch'
    for old, new in zip(original, rs):
        for i, (a, b) in enumerate(zip(old, new)):
            if a != b:
                assert old[h.index('SpellCommonAttribute.ID')] == '2555'
                assert h[i] in ['SpellCommonAttribute.OnPrepare', 'SpellCommonAttribute.BeforeEffect']
    write_table(out/'spell.txt', h, rs, enc)
    manifest = dict(input_hashes={n: hashlib.sha256((setting/n).read_bytes()).hexdigest()
                                 for n in ['spell.txt', 'modifier_tree.mdf']},
                    changes=changes, nodes=[], deployable_only_as_safety_prerequisite=True,
                    gameplay_restored=False, gui_verified=False, ws_verified=False,
                    basis='12800 is Bullet4 applying warrior aura1035, 7430 Character106 distance condition with branches. Neither is a valid mage2555 hook. No swap, no guessed replacement, all other cells preserved.')
    (out/'manifest.json').write_text(json.dumps(manifest, indent=2), encoding='utf-8')
    print(out)

if __name__ == '__main__':
    main()

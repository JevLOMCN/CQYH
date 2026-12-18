"""Restore beginner fireball using its own existing native child templates.

Input may be an earlier serial candidate to preserve that candidate's changes.
Never install this entire table over a later runtime baseline.
"""
from pathlib import Path
import hashlib, json, sys
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from catalog import ROOT
from native_config import Modifiers, read_table, write_table

def main():
    source = Path(sys.argv[1]) if len(sys.argv)>1 else ROOT/'setting'
    out = HERE/'basic-fireball-candidate'
    out.mkdir(exist_ok=True)
    tree = Modifiers(source/'modifier_tree.mdf')
    # Char79 checks a real object target;205casts object child,206position child.
    select = tree.node(0, 79, name='Mage_BasicFireball')
    target = tree.node(0, 205, (25600, 0, 0), 'Mage_BasicFireball')
    empty = tree.node(0, 206, (25601, 0, 0), 'Mage_BasicFireball')
    tree.link(select, yes=target, no=empty)
    h, rs, enc = read_table(source/'spell.txt')
    changes = []
    for row in rs:
        if len(row)<len(h):continue
        sid = row[h.index('SpellCommonAttribute.ID')]
        values = {}
        if sid == '2551':
            assert row[h.index('SpellCommonAttribute.OnExCast1')] == '0'
            values = dict(OnExCast1=103)
        elif sid == '2560':
            assert row[h.index('SpellCommonAttribute.OnCast')] == '0'
            values = dict(OnPrepare=17, OnCast=select, OnExCast1=71)
        elif sid in ('25600', '25601'):
            assert row[h.index('SpellCommonAttribute.OnCast')] == '0'
            values = dict(OnCast=105 if sid=='25600' else 103)
        for key, value in values.items():
            i=h.index('SpellCommonAttribute.'+key)
            changes.append(dict(id=sid, field=key, old=row[i], new=str(value)))
            row[i]=str(value)
    assert len(changes)==6
    write_table(out/'spell.txt', h, rs, enc)
    tree.write(out/'modifier_tree.mdf')
    prior = json.loads((source/'manifest.json').read_text(encoding='utf-8')) if (source/'manifest.json').is_file() else {}
    manifest=dict(input_hashes={n:hashlib.sha256((source/n).read_bytes()).hexdigest()
                                for n in ('spell.txt','modifier_tree.mdf')},
                  source=str(source), prior_manifest=prior, changes=changes, nodes=tree.added,
                  gui_verified=False, ws_verified=False,
                  basis='2560 has reference normal target/position projectile and own25600/25601templates but no handlers. Restore same native target preparation/selection as2531, selecting own children and using existing105single target/103scan-damage handlers.2551WSdescription is beginner IceStorm without rune effects, restore scan+damage103 at original563ms only. Keep authored speed, damage, cost,1813msCD,438msEx, learning and levels. Do not reuse2531/2537rune or proficiency hooks. No added missile/NPC, no invented stats. Real target hit, empty cast, travel timing, MP, CD, persistence pending.')
    (out/'manifest.json').write_text(json.dumps(manifest, indent=2),encoding='utf8')
    print(out)

if __name__=='__main__':main()

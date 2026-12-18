"""Restore actual Rogue cosmetic subcasts without adding damage or changing rank values."""
from pathlib import Path
import hashlib
import json
from native_config import Modifiers, read_table, write_table

SETTING = Path('D:/1.05/releases/ws-release-20261201-v2/runtime/bin/commonconfig/setting')
OUT = Path('D:/1.05/compat-audit-20261204/rogue-animation')


def main():
    OUT.mkdir(exist_ok=True)
    tree = Modifiers(SETTING / 'modifier_tree.mdf')
    h, rows, enc = read_table(SETTING / 'spell.txt')
    def node(key, args=(0, 0, 0), yes=0, no=0, next=0):
        ident = tree.node(0, key, args, 'RogueAnimation')
        tree.link(ident, yes=yes, no=no, next=next)
        return ident

    # Reference A_00 mode10 chooses one of the two hand animations, 50/50.
    # Char147 tests absence; its false branch selects an active poison coating.
    left = node(27, (15301, 0, 0))
    for aura, visual in [(15334, 15302), (15335, 15303), (15338, 15304), (15300, 15305)]:
        left = node(147, (aura, 0, 0), yes=left, no=node(27, (visual, 0, 0)))
    hands = node(39, (5000, 0, 0), yes=left, no=node(27, (15300, 0, 0)))
    changes = []
    for row in rows:
        if len(row) != len(h):
            continue
        def get(k): return row[h.index('SpellCommonAttribute.' + k)]
        if not get('ID').isdigit():
            continue
        sid, rune = get('ID'), int(get('RuneSlotID') or 0)
        values = {}
        if sid == '1530':
            assert get('OnExCast1') == '103' and get('ExCastTime1') == '250'
            assert get('OnExCast2') in ('', '0') and get('ExCastTime2') in ('', '0')
            # OnPrepare runs before the parent's94 and would start its subcast
            # in the wrong order. First normal update after94 plays the hand;
            # the original 250ms damage point remains untouched.
            values = {'OnExCast2': str(hands), 'ExCastTime2': '1'}
        elif sid == '1930':
            assert 0 <= rune <= 4 and get('OnExCast2') == '101'
            assert get('OnExCast3') == '18684'
            # The parent'sEx cue alone contains no emitter. Its real resource
            # lives in19300..19304.CastComponentList (one per inscription).
            cue = node(27, (19300 + rune, 0, 0), next=int(get('OnExCast3')))
            values = {'OnExCast3': str(cue)}
        if values:
            for k, v in values.items(): row[h.index('SpellCommonAttribute.' + k)] = v
            changes.append({'id': int(sid), 'rune': rune, 'fields': values})
    assert len(changes) == 6
    # Every cosmetic child exists for all actual parent ranks, and has no
    # damage/effect chain. This is not an alternate attack or resource bypass.
    children = set(range(15300, 15306)) | set(range(19300, 19305))
    for row in rows:
        if len(row) == len(h) and row[h.index('SpellCommonAttribute.ID')].isdigit() and int(row[h.index('SpellCommonAttribute.ID')]) in children:
            for k in ['OnCast', 'OnExCast1', 'OnExCast2', 'OnExCast3', 'BeforeEffect', 'AfterEffect']:
                assert row[h.index('SpellCommonAttribute.' + k)] in ('', '0'), (row[0], k)
    vh, vr, _ = read_table(SETTING / 'spell_var.txt')
    for sid in children:
        assert {int(r[vh.index('Level')]) for r in vr if len(r) == len(vh) and r[vh.index('ID')] == str(sid)} == {0, 1, 2, 3}, sid
    write_table(OUT / 'spell.txt', h, rows, enc)
    tree.write(OUT / 'modifier_tree.mdf')
    manifest = {'input_sha256': {n: hashlib.sha256((SETTING / n).read_bytes()).hexdigest() for n in ['spell.txt', 'modifier_tree.mdf']},
                'changes': changes, 'nodes': tree.added, 'unchanged_damage_point': '1530.Ex1=250ms/103;1930.Ex2=250ms/101',
                'reference': 'CYServer Database/SystemV0:1530 A_00 mode10,1930 success-effect subcasts; actual WS19300..19304 assets',
                'gui_verified': False}
    (OUT / 'manifest.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=2), encoding='utf8')
    print(json.dumps(manifest, ensure_ascii=False))


if __name__ == '__main__': main()

"""Read-only mage inventory, typed graph closure and reference evidence.

Run from any directory. Never connects to GS or writes runtime configuration.
"""
from pathlib import Path
import csv, hashlib, io, json, struct, sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from catalog import ROOT, crypto
from native_config import read_table

REFERENCE = Path('D:/TLCY/天龙传永/游戏数据/Database/System/技能数据')
CLIENT = Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config')
CHAR = ['CasterCheckNode', 'TargetCheckNode', 'OnLearn', 'OnForget', 'OnEquip',
        'OnUnEquip', 'OnPrepare', 'OnCast', 'OnBreak'] + [f'OnExCast{i}' for i in range(1, 6)]
BULLET = ['OnBulletCreate', 'BeforeRoll', 'AfterRoll', 'BeforeEffect', 'AfterEffect']
P = 'SpellCommonAttribute.'

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def table(path):
    h, rs, _ = read_table(path)
    return [dict(zip(h, r)) for r in rs if len(r) >= len(h)]

def main():
    setting = ROOT / 'setting'
    blob = (setting / 'modifier_tree.mdf').read_bytes()
    tag, version, count = struct.unpack_from('<IIi', blob)
    assert (tag, version) == (0x46434b4d, 4) and len(blob) == 12 + count * 3236
    nodes = [struct.unpack_from('<6i', blob, 12 + i * 3236) for i in range(count)]
    def closure(root):
        todo, seen, result = [root], set(), []
        while todo:
            ident = todo.pop()
            if not ident or ident in seen:
                continue
            seen.add(ident)
            if not 0 <= ident < count:
                result.append({'id': ident, 'error': 'out-of-range'})
                continue
            kind, parent, yes, no, nxt, function = nodes[ident]
            params = []
            for j in range(3):
                off = 12 + ident * 3236 + 152 + j * 1028
                params.append([struct.unpack_from('<i', blob, off)[0],
                               blob[off+4:off+1028].split(b'\0')[0].decode('utf-8', 'replace')])
            result.append(dict(id=ident, kind=kind, function=function, parent=parent,
                               yes=yes, no=no, next=nxt, params=params))
            todo.extend((yes, no, nxt))
        return result
    keys = crypto.load_tables(Path('D:/客户端加解密/keys/ws_pos_tables.bin'), None)
    raw = (CLIENT / 'spell.txt').read_bytes()
    text, _, _ = crypto.source_text(raw, keys)
    client = {(r.get(P+'ID'), r.get(P+'RuneSlotID')): r
              for r in csv.DictReader(io.StringIO(text), delimiter='\t')}
    spells = table(setting / 'spell.txt')
    # Folder defines audit ownership, including incorrectly masked/disabled roots.
    # A mask-only filter would hide 2531/2555/2556 and count common equipment skills.
    mage = [r for r in spells if r.get(P+'ID', '').isdigit()
            and r.get('PackageFolder') in ('02_Mage', '02_MageStrengthem')]
    records, errors = [], []
    for row in mage:
        sid, rune = row[P+'ID'], row[P+'RuneSlotID']
        hooks = {}
        for expected, fields in ((0, CHAR), (1, BULLET)):
            for field in fields:
                root = int(row.get(P+field) or 0)
                if not root:
                    continue
                graph = closure(root)
                hooks[field] = graph
                for n in graph:
                    if n.get('kind') != expected:
                        errors.append(dict(skill=sid, rune=rune, field=field, node=n['id'],
                                           expected_kind=expected, actual_kind=n.get('kind')))
        refs = []
        for path in sorted((REFERENCE / '技能数据').glob(sid + '-*.txt')):
            data = json.loads(path.read_text(encoding='utf-8-sig'))
            refs.append(dict(path=str(path), sha256=sha(path), data=data))
        c = client.get((sid, rune), {})
        records.append(dict(id=sid, rune=rune, root=row.get(P+'CanEquip') == '1',
                            native=row, ws_cast_type=c.get(P+'CastType'), hooks=hooks,
                            reference=refs, empty_hooks=not hooks,
                            gui_verified=False, ws_verified=False))
    report = dict(branch_scope='mage class1 mask2',
                  input_hashes={n: sha(setting/n) for n in
                                ('spell.txt', 'spell_var.txt', 'aura.txt', 'missile.txt', 'modifier_tree.mdf')},
                  client_sha256=hashlib.sha256(raw).hexdigest(),
                  node_count=count, typed_errors=errors, records=records,
                  note='Empty handlers are review candidates, not proven defects. No runtime writes or connections.')
    (HERE/'audit.json').write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')
    print(json.dumps(dict(rows=len(records), roots=sum(r['root'] and r['rune']=='0' for r in records),
                          typed_errors=errors), ensure_ascii=True))

if __name__ == '__main__':
    main()

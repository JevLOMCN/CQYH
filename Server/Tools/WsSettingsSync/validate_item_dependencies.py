"""Audit native item dependencies against original WS resources; stage only.

Never deploys, edits display names, or writes spell/skill graph tables. Blank
client server-scope fields are unknown, rather than authoritative zeroes.
"""
import argparse
import hashlib
import json
from collections import defaultdict
from pathlib import Path
import sync_basics as basic
import ws_settings_sync as crypto


def number(value):
    try:
        return int(value or 0)
    except ValueError:
        return 0


def disabled_socket_fix(row, original):
    # Zeroes must actually be present in the original resource. A blank field
    # can mean an omitted Server scope and cannot authorize changing balance.
    return (number(row.get('SocketCountMin')) > number(row.get('SocketCountMax'))
            and original.get('SocketChance') == '0'
            and original.get('SocketCountMax') == '0')


def audit(client, server, output, keys, scripts=None):
    client, server, output = map(lambda p: Path(p).resolve(), (client, server, output))
    crypto.reject_overlap(output, [client, server])
    tables = crypto.load_tables(Path(keys), None)
    output.mkdir(parents=True, exist_ok=True)
    report = {'sources': {}, 'issues': [], 'socket_repairs': [],
              'skill_event_graphs_modified': False,
              'limitations': ['Client blank server-scope values do not establish missing server behavior.',
                              'Rune class/level/group selection is audited separately from equipment IDs.']}
    def read(directory, name, encrypted=False):
        path = directory / name
        if not path.exists():
            return None
        raw = path.read_bytes()
        report['sources'][str(path)] = hashlib.sha256(raw).hexdigest()
        if encrypted:
            text, enc, _ = crypto.source_text(raw, tables)
            raw = text.encode(enc)
        return basic.load(raw)
    native = {n: read(server, n) for n in ('item.txt', 'item_armor.txt', 'attribute.txt', 'attribute_pool.txt', 'rune.txt', 'spell.txt')}
    source = {n: read(client, n, True) for n in ('item.txt', 'item_armor.txt', 'attribute.txt', 'attribute_pool.txt', 'rune.txt')}
    def issue(kind, **details):
        report['issues'].append(dict(kind=kind, **details))
    attrs = {r.get('AttributeID') for r in (native['attribute.txt'] or ([], [], [], ''))[2]}
    spells = {r.get('SpellCommonAttribute.ID') or r.get('TemplateID') or r.get('SpellID') for r in (native['spell.txt'] or ([], [], [], ''))[2]}
    pools = defaultdict(list)
    for row in (native['attribute_pool.txt'] or ([], [], [], ''))[2]:
        if number(row.get('AttributePoolID')) == 0:
            continue  # Native ReadPoolData explicitly accepts and skips sentinel.
        pools[row.get('AttributePoolID')].append(row)
        lo, hi = number(row.get('AttributeIDMin')), number(row.get('AttributeIDMax'))
        missing = [str(i) for i in range(lo, hi+1) if str(i) not in attrs] if 0 < lo <= hi < 10000000 else []
        if missing or lo <= 0 or hi < lo or number(row.get('Weight')) <= 0:
            issue('invalid_attribute_pool', row=row, missing_attributes=missing)
    for name in ('item.txt', 'item_armor.txt'):
        table = native[name]
        if not table:
            continue
        originals = {r['ID']: r for r in (source[name] or ([], [], [], ''))[2]}
        names = defaultdict(list)
        for row in table[2]:
            ident = row['ID']; original = originals.get(ident, {})
            names[row.get('Name', '')].append(ident)
            if name == 'item_armor.txt':
                if row.get('DurType') != 'DURTYPE_EQUIP':
                    issue('unsupported_equipment_durability', table=name, id=ident, value=row.get('DurType'), original=original.get('DurType'))
                if number(row.get('SocketCountMin')) > number(row.get('SocketCountMax')):
                    if disabled_socket_fix(row, original):
                        report['socket_repairs'].append({'id': ident, 'before': row['SocketCountMin'], 'after': '0'})
                        row['SocketCountMin'] = '0'
                    else:
                        issue('invalid_socket_range', id=ident, min=row.get('SocketCountMin'), max=row.get('SocketCountMax'), original={k: original.get(k) for k in ('SocketChance', 'SocketCountMin', 'SocketCountMax')})
                for field in ('WeatherAttrID', 'SpecialAttrID'):
                    if number(row.get(field)) and row[field] not in attrs:
                        available = any(r.get('AttributeID') == row[field] for r in (source['attribute.txt'] or ([], [], [], ''))[2])
                        issue('missing_attribute', id=ident, field=field, target=row[field], client_row_available=available)
                for i in range(1, 5):
                    field = 'AttributePoolID'+str(i)
                    if number(row.get(field)) and row[field] not in pools:
                        issue('missing_attribute_pool', id=ident, field=field, target=row[field], active=number(row.get('PoolChance'+str(i))) > 0)
            if number(row.get('SpellID')) and row['SpellID'] not in spells:
                issue('missing_item_spell', table=name, id=ident, spell=row['SpellID'])
            script = row.get('Script', '')
            if script and scripts and not (Path(scripts) / script.replace('\\', '/').lstrip('/')).is_file():
                issue('script_not_found_at_root', table=name, id=ident, script=script)
            # Preserve client-specific one-class restrictions verbatim.
            expected = basic.seven_classes(original.get('RequireClass', ''))
            if expected and row.get('RequireClass') != expected:
                issue('class_mismatch', table=name, id=ident, expected=expected, actual=row.get('RequireClass'))
        for display, ids in names.items():
            if display and len(ids) > 1:
                issue('duplicate_display_name_requires_loader_fix', table=name, name=display, ids=ids)
        (output/name).write_bytes(basic.dump(table))
    for row in (native['rune.txt'] or ([], [], [], ''))[2]:
        if number(row.get('SpellID')) and row['SpellID'] not in spells:
            issue('missing_rune_spell', rune=row.get('RuneID'), spell=row['SpellID'])
    report['rune_class_counts'] = dict(__import__('collections').Counter(r.get('Class', '') for r in (native['rune.txt'] or ([], [], [], ''))[2]))
    client_runes = (source['rune.txt'] or ([], [], [], ''))[2]
    report['client_rune_class_counts'] = dict(__import__('collections').Counter(r.get('Class', '') for r in client_runes))
    native_rune_ids = {r.get('RuneID') for r in (native['rune.txt'] or ([], [], [], ''))[2]}
    for row in client_runes:
        if number(row.get('RuneID')) and row['RuneID'] not in native_rune_ids:
            issue('client_rune_absent', rune=row['RuneID'], spell=row.get('SpellID'), cls=row.get('Class'))
    (output/'dependency-report.json').write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')
    return report


if __name__ == '__main__':
    p = argparse.ArgumentParser()
    for name in ('client', 'server', 'output', 'keys'):
        p.add_argument('--'+name, required=True)
    p.add_argument('--scripts')
    a = p.parse_args()
    r = audit(a.client, a.server, a.output, a.keys, a.scripts)
    print(json.dumps({'issues': len(r['issues']), 'socket_repairs': len(r['socket_repairs'])}))

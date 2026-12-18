"""Stage narrow Sorcerer target/knockback repairs over the current working data."""
from pathlib import Path
import argparse, hashlib, json, shutil
from rebuild_chains import Nodes, read_table, write_table, PREFIX, STRIDE

def build(current, output):
    current, output = Path(current).resolve(), Path(output).resolve()
    assert current != output
    output.mkdir(parents=True, exist_ok=True)
    raw = (current/'modifier_tree.mdf').read_bytes()
    nodes = Nodes(raw)
    before_count = nodes.count
    h, spells, enc = read_table(current/'spell.txt')
    _, variables, _ = read_table(current/'spell_var.txt')
    # Original spell_var X4 is in grids: base/rune1=3, rune3=5 at all levels.
    distances = {}
    for rune in (0, 1, 3):
        values = set()
        for row in variables:
            if row.get('ID') == '3206' and row.get('RuneSlotID') == str(rune):
                for i in range(1, 13):
                    if row.get(f'Variable{i}') == 'X4': values.add(int(row[f'Value{i}']))
        assert values == ({5} if rune == 3 else {3}), values
        distances[rune] = values.pop()
    push = {}
    for rune, grids in distances.items():
        # Native Bullet3 uses centimetres; one Mir grid is128cm. Reuse the
        # existing native1000cm/s forced-move rate, not a claimed recovered rate.
        move = nodes.add(f'3206_r{rune}_Knockback', 3, (grids*128, 1000, 0), kind=1)
        push[rune] = nodes.add(f'3206_r{rune}_LowerLevelOnly', 52, kind=1, next_node=move)
    single = nodes.add('3216_LiveSingleHit', 5)
    # Key250 resolves THIS request's object at effect time with normal target,
    # distance and tolerance checks. Its false branch keeps authored ground AoE.
    area_hit = nodes.add('3216_GroundHit', 6)
    area = nodes.add('3216_GroundScan', 70, next_node=area_hit)
    target = nodes.add('3216_LiveRequestTarget', 250, next_node=single, false_node=area)
    changes = []
    for row in spells:
        sid = row.get(PREFIX+'ID')
        rune = int(row.get(PREFIX+'RuneSlotID') or 0)
        updates = {}
        if sid == '3206' and rune in push: updates['AfterEffect'] = push[rune]
        if sid == '3216': updates['OnCast'] = target
        for key, value in updates.items():
            field = PREFIX+key
            changes.append({'id':int(sid), 'rune':rune, 'field':key,
                            'before':row[field], 'after':str(value)})
            row[field] = str(value)
    assert len(changes) == 7
    assert nodes.raw[12:12+before_count*STRIDE] == raw[12:]
    (output/'modifier_tree.mdf').write_bytes(nodes.raw)
    write_table(output/'spell.txt', h, spells, enc)
    report = {'input':str(current), 'old_nodes':before_count, 'new_nodes':nodes.count,
              'old_nodes_unchanged':True, 'changes':changes,
              'knockback_distance_grids':distances,
              'knockback_speed':'existing native1000cm/s; reconstructed timing',
              'rune2_no_knockback':True, 'native_level_and_forced_move_checks_retained':True}
    report['hashes'] = {f:hashlib.sha256((output/f).read_bytes()).hexdigest()
                        for f in ('spell.txt','modifier_tree.mdf')}
    (output/'verification.json').write_text(json.dumps(report, indent=2), encoding='utf8')
    return report

if __name__ == '__main__':
    p=argparse.ArgumentParser();p.add_argument('--current',required=True);p.add_argument('--output',required=True)
    a=p.parse_args();print(json.dumps(build(a.current,a.output)))

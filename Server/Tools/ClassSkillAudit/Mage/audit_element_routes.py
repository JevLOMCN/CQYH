"""Verify cross-element rune fallback against reference routers and native values."""
import hashlib
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from native_config import read_table


def main():
    reference = Path('D:/TLCY/天龙传永/游戏数据/Database/System/技能数据/技能数据')
    rows = []
    files = {}
    for element, name in enumerate(('火', '冰', '雷')):
        paths = list(reference.glob(f'2558*全铭文-{name}系-触发判定.txt'))
        assert len(paths) == 1
        path = paths[0]
        files[str(path)] = hashlib.sha256(path.read_bytes()).hexdigest()
        data = json.loads(path.read_text(encoding='utf-8-sig'))
        nodes = list(data['节点列表'].values())
        assert len(nodes) == 4
        for rune in range(4):
            selected = [n for n in nodes if n.get('所需铭文编号') == 25580 + rune]
            assert len(selected) == 1
            n = selected[0]
            assert n['验证铭文技能'] and n['同组铭文无效']
            ordinary = '无铭文' in n['触发技能名字']
            assert ordinary == (element != (-1, 0, 2, 1)[rune])
            rows.append(dict(element=element, rune=rune, ordinary=ordinary,
                             reference_child=n['触发技能名字']))
    path = Path('D:/1.05/server-runtime-ws/bin/commonconfig/setting/spell_var.txt')
    h, rs, _ = read_table(path)
    values = {(int(r[h.index('RuneSlotID')]), int(r[h.index('Level')])): int(r[h.index('Value1')])
              for r in rs if r and r[0] == '2558'}
    assert len(values) == 16
    assert all(values[(rune, rank)] == (11000, 14000, 17000, 20000)[rank]
               for rune in range(4) for rank in range(4))
    report = dict(success=True, reference_files_sha256=files, routing_matrix=rows,
                  native_parameter_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
                  native_coefficients_equal_across_runes=True, parameter_checks=16,
                  matching_rune_special_effects_restored=False, ws_verified=False)
    (HERE / 'element-route-audit.json').write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding='utf8')
    print('12 reference routes and 16 native coefficient rows verified; WS=false')


if __name__ == '__main__':
    main()

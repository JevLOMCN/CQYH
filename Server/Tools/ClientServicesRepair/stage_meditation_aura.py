"""Stage only the reference meditation aura; preserve every other raw row."""
from pathlib import Path
import argparse, hashlib, json, sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'ClassSkillAudit'))
from native_config import read_table


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--setting', type=Path, required=True)
    p.add_argument('--out', type=Path, required=True)
    args = p.parse_args()
    src = args.setting / 'aura.txt'
    assert src.resolve() != (args.out / 'aura.txt').resolve()
    h, rows, enc = read_table(src)
    values = {k: '0' for k in h}
    values.update(Index='PlayerBuff.2527_ExpGet_1', TemplateID='2527', BuffName='冥想', Group='2527',
                  Duration='7200000', Delay='9000', Interval='9000', InitStackCount='1',
                  MaxStackCount='1', SaveToDB='1', StackSameIdSameCaster='1',
                  StackSameIdDiffCaster='1', StackSameTypeSameCaster='3',
                  StackSameTypeDiffCaster='3', StackSameGroupSameCaster='3',
                  StackSameGroupDiffCaster='3')
    original = src.read_bytes()
    text = original.decode(enc)
    lines = text.splitlines(keepends=True)
    hits = [i for i, line in enumerate(lines)
            if dict(zip(h, line.rstrip('\r\n').split('\t'))).get('TemplateID') == '2527']
    assert len(hits) <= 1
    line = '\t'.join(values[k] for k in h) + '\r\n'
    if hits:
        lines[hits[0]] = line
    else:
        assert text.endswith('\n')
        lines.append(line)
    result = ''.join(lines).encode(enc)
    args.out.mkdir(parents=True, exist_ok=True)
    (args.out / 'aura.txt').write_bytes(result)
    (args.out / 'meditation-manifest.json').write_text(json.dumps({
        'input_sha256': hashlib.sha256(original).hexdigest(),
        'output_sha256': hashlib.sha256(result).hexdigest(),
        'aura': values, 'server_code_required': True, 'deployment_performed': False
    }, ensure_ascii=False, indent=2), encoding='utf-8')


if __name__ == '__main__':
    main()

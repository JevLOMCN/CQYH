"""Create server-only arena overlays. Run on current setting folder, output to staging."""
from pathlib import Path
import sys

src, out = map(Path, sys.argv[1:])
if out.resolve() == src.resolve():
    raise ValueError("Specify a separate staging folder")
ids = ('94', '96', '97', '98', '99', '100', '101')
out.mkdir(parents=True, exist_ok=True)


def overlay(name):
    raw = (src/name).read_bytes()
    enc = 'utf16' if raw.startswith(b'\xff\xfe') else 'utf-8-sig' if raw.startswith(b'\xef\xbb\xbf') else 'utf8'
    lines = raw.decode(enc).splitlines(keepends=True)
    nl = '\r\n' if lines[0].endswith('\r\n') else '\n'
    columns = lines[0].rstrip('\r\n').split('\t')
    key = columns.index('SceneID')
    index = {}
    for i, line in enumerate(lines):
        values = line.rstrip('\r\n').split('\t')
        if len(values) > key and values[key] in (*ids, '227'):
            assert values[key] not in index
            index[values[key]] = i
    for scene in ids:
        if name == 'scene.txt':
            row = index[scene]
            values = lines[row].rstrip('\r\n').split('\t')
            assert values[columns.index('Type')] == '9'
            assert values[columns.index('ConfigName')] == 'MirAct30_' + str(int(scene)-93)
            # estSoloDungeon routes by explicit instance ID without a per-team dungeon lock.
            fields = dict(Type='10', CannotUseScroll='1', MinPlayerLevel='30',
                          MaxPlayerLevel='99', InitLineCount='0')
        else:
            assert scene not in index
            row = len(lines)
            if not lines[-1].endswith('\n'):
                lines[-1] += nl
            lines.append('')
            values = lines[index['227']].rstrip('\r\n').split('\t')
            # Only the tournament roster manager can admit a player via JumpTo.
            fields = dict(SceneID=scene, MinLevel='30', MaxLevel='99',
                          MaxEnterCount='0', RoleLimit='11')
        for key_name, value in fields.items():
            values[columns.index(key_name)] = value
        lines[row] = '\t'.join(values) + nl
    (out/name).write_bytes(''.join(lines).encode(enc))


overlay('scene.txt')
overlay('dungeon.txt')

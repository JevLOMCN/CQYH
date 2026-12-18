"""Recover event names from full1.05 MMOAbility property dumps, not stale IDs."""
from pathlib import Path
import argparse,json,re,hashlib

def collect(root):
    records=[]
    for path in sorted(Path(root).glob('*.log')):
        for section in re.split(r'(?=^EXPORT )',path.read_text(encoding='utf-8-sig'),flags=re.M):
            first=section.splitlines()[0] if section else ''
            if 'class=MMOAbility ' not in first:continue
            match=re.search(r'^PROP SpellCommonAttribute .*? value=(.*?)(?: raw=|$)',section,re.M)
            if not match:continue
            value=match[1];ident=re.search(r'\bID=(\d+)',value)
            if not ident:continue
            rune=re.search(r'\bRuneSlotID=(\d+)',value)
            events=dict(re.findall(r'\b(On\w+|BeforeEffect|AfterEffect)=([^,]+?) \(-?\d+\)',value))
            records.append({'id':int(ident[1]),'rune':int(rune[1]) if rune else 0,
                            'object':first.split()[1],'events':events,'source_log':path.name})
    assert len({(r['id'],r['rune']) for r in records})==len(records)
    return records

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('logs');parser.add_argument('output');args=parser.parse_args()
    records=collect(args.logs);Path(args.output).write_text(json.dumps(records,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({'objects':len(records),'single_casts':sum(r['events'].get('OnCast')=='SingleBulletEffect' for r in records)}))

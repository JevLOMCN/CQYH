"""Restore authoritative WS Mage rune identities without inventing drop odds."""
from pathlib import Path
import csv,hashlib,io,json,sys
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
from catalog import ROOT,crypto
from native_config import read_table

def main():
    out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
    source=ROOT/'setting/rune.txt';raw=source.read_bytes();h,rs,enc=read_table(source)
    audit=json.loads((HERE.parent/'Mage/audit.json').read_text(encoding='utf8'))
    ids={r['id'] for r in audit['records'] if r['root']}
    client=Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\rune.txt')
    keys=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(client.read_bytes(),keys)
    existing={r[h.index('RuneID')] for r in rs if len(r)>=len(h)}
    added=[]
    for c in csv.DictReader(io.StringIO(text),delimiter='\t'):
        if c['SpellID'] not in ids or c['RuneID'] in existing:continue
        row={k:'0' for k in h};row.update({k:v for k,v in c.items() if k in row and v!=''})
        row.update(Class='clsMage',Weight='0',Weight_1='0',RuneName='WS Rune '+c['RuneID'],所属职业='Mage',概率='0%')
        added.append(row);existing.add(c['RuneID'])
    assert added,'No missing Mage identities; do not generate a no-op deployment'
    ae='utf-8' if enc.lower().replace('_','-')=='utf-8-sig' else ('utf-16-le' if raw.startswith(b'\xff\xfe') else 'utf-16-be') if enc.lower().replace('_','-').startswith('utf-16') else enc
    suffix=('' if raw.endswith('\n'.encode(ae)) else '\r\n')+'\r\n'.join('\t'.join(row[k] for k in h) for row in added)+'\r\n'
    result=raw+suffix.encode(ae);assert result.startswith(raw)
    (out/'rune.txt').write_bytes(result)
    (out/'manifest.json').write_text(json.dumps({'input_hashes':{'rune.txt':hashlib.sha256(raw).hexdigest()},'added':added,
        'client_sha256':hashlib.sha256(client.read_bytes()).hexdigest(),'old_bytes_preserved':True,
        'scope':'Identity/class/level/group metadata for real equipment recognition and save/load. All new weights explicitly0; existing issuance odds unchanged. No assertion of reroll acquisition or new probabilities.',
        'ws_verified':False,'gui_verified':False},ensure_ascii=False,indent=2),encoding='utf8')
    print(json.dumps({'added':len(added),'rune_ids':[r['RuneID'] for r in added],'old_bytes_preserved':True}))
if __name__=='__main__':main()

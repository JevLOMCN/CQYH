"""Read-only root inventory of WS/native cast semantics, including WS5."""
from pathlib import Path
import csv,hashlib,io,json
from catalog import ROOT,crypto,rows

def main():
    path=Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\spell.txt');raw=path.read_bytes()
    keys=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(raw,keys)
    client={(d.get('SpellCommonAttribute.ID'),d.get('SpellCommonAttribute.RuneSlotID')):d for d in csv.DictReader(io.StringIO(text),delimiter='\t')}
    folders={'01_Warrior','02_Mage','03_Archer','04_Assassin','05_Taoist','06_Spear'}
    mapped_active={1046,1047,2049,2052,2057,1532,1533,1538,1540,1545,1546,1547,1209,1212,1213,1214}
    records=[]
    for d in rows('spell.txt'):
        sid=d.get('SpellCommonAttribute.ID');rune=d.get('SpellCommonAttribute.RuneSlotID')
        if not sid or not sid.isdigit() or rune!='0' or d.get('SpellCommonAttribute.CanEquip')!='1' or d.get('PackageFolder') not in folders:continue
        src=client.get((sid,rune))
        if not src:continue
        ws=int(src['SpellCommonAttribute.CastType']);native=int(d['SpellCommonAttribute.CastType']);expected=(1 if int(sid) in mapped_active else None) if ws==5 else ws
        records.append({'id':int(sid),'folder':d.get('PackageFolder'),'ws_type':ws,'native_type':native,'expected_native':expected,'needs_review':expected is None or native!=expected})
    report={'client_sha256':hashlib.sha256(raw).hexdigest(),'server_sha256':hashlib.sha256((ROOT/'setting'/'spell.txt').read_bytes()).hexdigest(),'client_changed':False,'records':records,'note':'WS5requires per-root semantic mapping. Verified timed active roots map native1; hybrid passive1032 and other unknown5roots remain review items, not automatically forced active. Native switch4 may be appropriate for modes. Six profession folders only; no equipment/monster/Sorcerer scope expansion.'}
    out=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129\cast-type-compat-audit.json');out.write_text(json.dumps(report,indent=2),encoding='utf-8')
    print(json.dumps({'roots':len(records),'needs_review':[r for r in records if r['needs_review']],'ws5':[r for r in records if r['ws_type']==5]},ensure_ascii=True))
if __name__=='__main__':main()

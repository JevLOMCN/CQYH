"""Read-only evidence: WS type5 defensive casts map to native active1."""
from pathlib import Path
import csv,hashlib,io,json
from catalog import ROOT,crypto
from native_config import read_table

def main():
    base=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
    source=Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\spell.txt');raw=source.read_bytes()
    keys=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,encoding,kind=crypto.source_text(raw,keys)
    def records(path):
        h,rs,_=read_table(path);return {(r[h.index('SpellCommonAttribute.ID')],r[h.index('SpellCommonAttribute.RuneSlotID')]):dict(zip(h,r)) for r in rs if len(r)>=len(h)}
    live=records(ROOT/'setting'/'spell.txt');candidate=records(base/'warrior-defense-candidate'/'spell.txt');result=[]
    for r in csv.DictReader(io.StringIO(text),delimiter='\t'):
        sid=r.get('SpellCommonAttribute.ID');rune=r.get('SpellCommonAttribute.RuneSlotID');key=(sid,rune)
        if sid in ('1046','1047'):
            assert r['SpellCommonAttribute.CastType']=='5'
            assert candidate[key]['SpellCommonAttribute.CastType']=='1'
            result.append({'id':int(sid),'rune':int(rune),'actual_ws_client_type':5,'native_before':int(live[key]['SpellCommonAttribute.CastType']),'native_candidate_type':1})
    assert len(result)==7 and hashlib.sha256(source.read_bytes()).hexdigest()==hashlib.sha256(raw).hexdigest()
    report={'success':True,'source':str(source),'source_sha256':hashlib.sha256(raw).hexdigest(),'encoding':encoding,'format':kind,'client_changed':False,'records':result,'basis':'WS Shipping uses5 for these timed MP-consuming defensive skills; native enum5isTotal, so its server records must map to active1. Do not blindly copy5 to native or1 to WSclient. C#B01/A01 and actual WSdescriptions establish timed activation. Original client data preserved; only server mappings repaired. GUI false.'}
    (base/'warrior-client-cast-type-audit.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report,ensure_ascii=True))
if __name__=='__main__':main()

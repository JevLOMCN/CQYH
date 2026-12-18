"""Prove candidates preserve every unrelated row and original MDF record."""
from pathlib import Path
from collections import Counter
import hashlib,json,struct,sys
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from catalog import ROOT
from native_config import read_table
POLICY={
 'core':{'spell.txt':{'3019','3020','3021','3028','30280'},'spell_var.txt':{'30280'}},
 'shield':{'spell.txt':{'3025'},'aura.txt':{'30250','30252','30254','30256'}},
 'moon':{'spell.txt':{'3024','6068','6069','6070','60690'},'spell_var.txt':{'6068','6069','6070','60690'},'npc.txt':{'2481','2482','2483','2484'},'pet.txt':{'10','11','12','13'},'new_ai.txt':{'2481','2482','2483','2484'},'aura.txt':{'60690'}},
 'strengthen':{'spell.txt':{'31040'},'aura.txt':{'31010','31011','31040'}},
 'basic-variants':{'spell.txt':{'3015'}}}
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
    reports=[]
    for kind,files in POLICY.items():
        folder=BASE/('candidate-'+kind);manifest=json.loads((folder/'manifest.json').read_text(encoding='utf-8'))
        result={'candidate':kind,'success':False,'preserved':{}}
        for name,digest in manifest['input_hashes'].items():assert sha(ROOT/'setting'/name)==digest,('Baseline changed, regenerate before integration',kind,name)
        for name,ids in files.items():
            h,b,e=read_table(ROOT/'setting'/name);hh,c,ee=read_table(folder/name);assert (h,e)==(hh,ee)
            field={'spell.txt':'SpellCommonAttribute.ID','spell_var.txt':'ID','aura.txt':'TemplateID','npc.txt':'TemplateID','new_ai.txt':'AIID','pet.txt':'ID'}[name];idx=h.index(field)
            untouched=lambda rs:Counter(tuple(r) for r in rs if len(r)<=idx or r[idx] not in ids)
            assert untouched(b)==untouched(c),('Unrelated rows changed',kind,name)
            if kind=='basic-variants':
                keep=lambda rs:Counter(tuple(r) for r in rs if len(r)>h.index('SpellCommonAttribute.RuneSlotID') and r[idx]=='3015' and r[h.index('SpellCommonAttribute.RuneSlotID')]!='2')
                assert keep(b)==keep(c),'Unrelated Wuji runes changed'
            result['preserved'][name]=sum(untouched(b).values())
        if (folder/'modifier_tree.mdf').exists():
            source=(ROOT/'setting/modifier_tree.mdf').read_bytes();candidate=(folder/'modifier_tree.mdf').read_bytes()
            assert candidate[12:len(source)]==source[12:],'Existing modifier records overwritten'
            count=struct.unpack_from('<i',source,8)[0];result['preserved_mdf_nodes']=count
            assert struct.unpack_from('<i',candidate,8)[0]>=count
        result['success']=True;reports.append(result)
    report={'success':True,'candidates':reports,'live_writes':False,'ws_verified':False,'gui_verified':False}
    (BASE/'audit/isolation-verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report))
if __name__=='__main__':main()

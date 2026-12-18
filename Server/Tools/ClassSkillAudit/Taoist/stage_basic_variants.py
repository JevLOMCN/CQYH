"""Restore verified orphan active variants without global type/timing rewrites."""
from pathlib import Path
import argparse,hashlib,json,sys
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from catalog import ROOT
from native_config import read_table,write_table
def main():
    p=argparse.ArgumentParser();p.add_argument('--setting',type=Path,default=ROOT/'setting');p.add_argument('--output',type=Path,default=BASE/'candidate-basic-variants');a=p.parse_args();a.output.mkdir(exist_ok=True)
    h,rs,e=read_table(a.setting/'spell.txt');pre='SpellCommonAttribute.';changes=[]
    for r in rs:
        if len(r)<len(h) or r[h.index(pre+'ID')]!='3015' or r[h.index(pre+'RuneSlotID')]!='2':continue
        assert r[h.index(pre+'CastType')]=='0' and r[h.index(pre+'OnCast')]=='0'
        # ActualWS5andthe variant's own description promise immediate active
        # activation, longerX1=8000rather than6000, not an equipped passive.
        v={'CastType':1,'OnCast':1754,'HardTime':0,'HardTimeAffectedByCharLevel':0}
        for k,x in v.items():r[h.index(pre+k)]=str(x)
        changes.append({'id':3015,'rune':2,'fields':v})
    assert len(changes)==1;write_table(a.output/'spell.txt',h,rs,e)
    manifest={'input_hashes':{'spell.txt':hashlib.sha256((a.setting/'spell.txt').read_bytes()).hexdigest()},'changes':changes,'basis':'ActualWS3015rune2type5, ownWSdescription says no casting animation and longer duration. Native incorrectlypassive0and no handlers. Reuse authored1754selfaura30150with ownX1=8000.. rather than ordinary6000; keepMP14.. and cooldowns. HardTime0is specificno-animationvariant, not a batchtype/timingfix. No newMDF, ABI, attributes or client edits. Base30150maxTaoX2and native rollback retained. Actual33activation/normalMP/expiry requireWSvalidation.','gui_verified':False,'ws_verified':False}
    (a.output/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8');print(a.output)
if __name__=='__main__':main()

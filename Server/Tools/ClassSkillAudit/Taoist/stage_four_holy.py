"""Remove legacy undead-only32 modifier; dedicated WS max-Holy hook owns it."""
from pathlib import Path
import argparse,hashlib,json,struct,sys
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from native_config import read_table,write_table
def main():
    p=argparse.ArgumentParser();p.add_argument('--setting',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.mkdir(exist_ok=True)
    h,rs,e=read_table(a.setting/'aura.txt');rows=[r for r in rs if len(r)>=len(h) and r[h.index('TemplateID')]=='30274'];assert len(rows)==1
    r=rows[0];index=h.index('OnAppendID');ident=int(r[index]);assert ident>0
    blob=(a.setting/'modifier_tree.mdf').read_bytes();offset=12+ident*3236;record=struct.unpack_from('<6i',blob,offset)
    assert record[0]==0 and record[5]==1 and blob[offset+156:offset+1180].split(b'\0')[0]==b'32','Unexpected legacy modifier; review baseline'
    r[index]='0';write_table(a.output/'aura.txt',h,rs,e)
    m={'input_hashes':{n:hashlib.sha256((a.setting/n).read_bytes()).hexdigest() for n in ('aura.txt','modifier_tree.mdf')},'changes':[{'aura':30274,'OnAppendID_before':ident,'OnAppendID_after':0}],'basis':'NativecatHolyDmg32 is undead-only, whereas currentWS Holy maximum is random0..maximum against any target (existing spear contract). Remove only this new Four aura legacy32 modifier. Dedicated AddHolyDamage uses nativeX6 maximum via perAura snapshot at the same post-defense/pre-global-scaling hook as spear, including AoEquarter scaling. Existing native32, other classes and ABI stay unchanged. Bounded64 debug lines onlyforwsflow_ownedtestaccounts record actual random rolls and before/after values; no RNG override. OldMDF record retained byte-exact, now orphaned. Requires actual damage and natural expiry verification.','ws_verified':False,'gui_verified':False}
    (a.output/'manifest.json').write_text(json.dumps(m,indent=2),encoding='utf-8');print(a.output)
if __name__=='__main__':main()

"""Append exact Eagle/Tiger capture entries to an isolated latest candidate."""
from pathlib import Path
import argparse,hashlib,json,sys
sys.path.insert(0,str(Path(__file__).resolve().parent.parent))
from catalog import ROOT
from native_config import Modifiers,read_table,write_table

def main():
    p=argparse.ArgumentParser();p.add_argument('--setting',type=Path,default=ROOT/'setting');p.add_argument('--output',type=Path,required=True);a=p.parse_args()
    a.output.mkdir(parents=True,exist_ok=True)
    tree=Modifiers(a.setting/'modifier_tree.mdf')
    h,rs,enc=read_table(a.setting/'spell.txt');changes=[]
    for r in rs:
        if len(r)<len(h) or r[h.index('SpellCommonAttribute.ID')] not in ('2555','2556'):continue
        sid=int(r[h.index('SpellCommonAttribute.ID')]);assert r[h.index('SpellCommonAttribute.RuneSlotID')]=='0'
        edits={'CasterCheckNode':tree.node(0,268,(sid,2,0),'Mage_Guard_Precheck'),
               'TargetCheckNode':tree.node(0,268,(sid,3,0),'Mage_Guard_Target'),
               'OnCast':tree.node(0,268,(sid,0,0),'Mage_Guard_Convert'),
               'OnPrepare':0,'BeforeEffect':0,'TargetObjectType':2,'TargetRelationship':7,'LockType':5}
        for k,v in edits.items():
            idx=h.index('SpellCommonAttribute.'+k);changes.append({'id':sid,'field':k,'before':r[idx],'after':str(v)});r[idx]=str(v)
    assert len(changes)==16
    write_table(a.output/'spell.txt',h,rs,enc);tree.write(a.output/'modifier_tree.mdf')
    report={'requires_public_integration':'mage_guard_capture.h/.cpp + Char268 dispatch + CMake',
            'input_hashes':{n:hashlib.sha256((a.setting/n).read_bytes()).hexdigest() for n in ('spell.txt','modifier_tree.mdf')},
            'changes':changes,'nodes':tree.added,'ws_verified':False,'gui_verified':False,
            'basis':'Actual WS2555/2556 describe capturing Eagle/Tiger. Exact native templates1091/1191 and1192, no name-based friendly NPC conversion, no player/pet theft, capacity check before normal costs. Preserve existing class/weapon/cooldown/learning. Native Mage pet3 lifetime2h and maxgrowth7 explicitly reconstructed from2541; do not claim orphanX1=1650 is a time value. Source template is retained, no replacement with skeleton/holy beast.'}
    (a.output/'manifest.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf8');print(a.output)
if __name__=='__main__':main()

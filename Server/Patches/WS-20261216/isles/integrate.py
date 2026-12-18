from pathlib import Path
import sys,shutil
here=Path(__file__).resolve().parent
root=here.parents[3]
src=root/'Server/NewServer/src/gameworld'
build=Path('D:/1.05/compat-audit-20261216/isles')
build.mkdir(exist_ok=True,parents=True)
files={}
def inject(rel,anchor,extra,replace=False):
 f=src/rel
 blob=files.get(f,f.read_bytes())
 if extra.encode() in blob:return
 assert blob.count(anchor.encode())==1,(rel,anchor)
 files[f]=blob.replace(anchor.encode(),extra.encode()+(b'' if replace else anchor.encode()))
chapter='object/ws_chapter_npc.cpp'
inject(chapter,'#include "ws_scholar.inc"','#include "ws_scholar.inc"\n#include "ws_isles.inc"',True)
inject(chapter,'#include "trade.h"','#include "spell_config.h"\n')
inject(chapter,'    if (scholar::Matches','    if(auto* text=isles::Root(role,npc))return text;\n')
inject(chapter,'    if (scholar::Select','    if(isles::Select(role,npc,option,result))return true;\n')
inject('item/item_bag.cpp','        int appearanceResult=errItemCannotUse;', '#include "ws_isles_item.inc"\n')
inject('object/ws_appearance_runtime.cpp','    if(r->GetFirstAura(2596))attributes[catMaxHp]+=100;', '''    if(r->GetFirstAura(43341))attributes[catMaxHp]+=25;
    else if(r->GetFirstAura(43342))attributes[catMaxHp]+=30;
    else if(r->GetFirstAura(43343))attributes[catMaxHp]+=40;
''')
inject('spell/spell_bullet.cpp','        const int extra=bag->WargearFlatDamage();','''        if(poTarget->GetObjType()==otNpc && poCaster->GetScene() && poCaster->GetScene()->GetSceneTempID()==104){
            const auto* data=static_cast<CNpc*>(poTarget)->GetNpcData();
            if(data&&(data->nTemplateID==2793||data->nTemplateID==2794||data->nTemplateID==2795||data->nTemplateID==2798)){
                const int pct=poCaster->GetFirstAura(43343)?20:poCaster->GetFirstAura(43342)?10:poCaster->GetFirstAura(43341)?5:0;
                m_llEffectValue+=m_llEffectValue*pct/100;
            }
        }
''')
inject('quest/quest_list.cpp','    {10000238, 102, 102, 0, {0, 0, 0, 0}},','    {10000237, 104, 104, 0, {0, 0, 0, 0}},\n    {10000238, 104, 104, 0, {0, 0, 0, 0}},',True)
for folder,name in [('object','ws_isles.inc'),('item','ws_isles_item.inc')]:
 files[src/folder/name]=(here/name).read_bytes()
for f,blob in files.items():
 (build/f.name).write_bytes(blob)
 if '--apply' in sys.argv:f.write_bytes(blob)
rain=build.parent/'rain'
cmd=(rain/'both.cmd').read_text().split('cl @"')[0]
for f in files:
 if f.suffix!='.cpp':continue
 rsp=(rain/'quest_list.rsp').read_text().split('/Fo"')[0]
 rsp=f'/I"{f.parent}" /I"{src}/object" '+rsp+f'/Fo"{build/f.stem}.obj" /Fd"{build/f.stem}.pdb" "{build/f.name}"'
 (build/(f.stem+'.rsp')).write_text(rsp)
 cmd+=f'cl @"{build/f.stem}.rsp" >"{build/f.stem}.log" 2>&1\n'
(build/'build.cmd').write_text(cmd)
print([f.name for f in files])

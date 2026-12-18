"""Trace actual charm conversion and pet AI/expiry without creating an entity."""
from pathlib import Path
import hashlib,json,sys
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
from catalog import ROOT
from native_config import read_table

def rows(path):
    h,rs,_=read_table(path)
    return [dict(zip(h,r)) for r in rs if len(r)>=len(h)]

def main():
    report=json.loads((HERE/'audit.json').read_text(encoding='utf8'))
    pet=[r for r in rows(ROOT/'setting/pet.txt') if r.get('BornType')=='petBornByMage']
    assert pet and {r['ID'] for r in pet}=={'3'} and {r['AIID'] for r in pet}=={'9292'}
    scripts=[ROOT/'script/newai/magepet/main.lua',ROOT/'script/newai/sub_tree/pet_sub_tree.lua']
    chains=[]
    for skill in report['records']:
        if skill['id']!='2541':continue
        for hook,graph in skill['hooks'].items():
            for n in graph:
                if n.get('kind')==1 and n.get('function') in (97,115,122):
                    chains.append(dict(skill=skill['id'],rune=skill['rune'],hook=hook,node=n))
    result=dict(scope='2541Charm actual native conversion, not invented summon template',
                conversion_nodes=chains,pet_rows=pet,
                script_sha256={str(p):hashlib.sha256(p.read_bytes()).hexdigest() for p in scripts},
                source_facts=[
                    'ModifierBullet97/122 retain target NPC template, Die silent/RemoveCorpse then SpawnPet, TransformToPet and AddPet.',
                    'Traced conversions pass pet type3 and authored7200000/8400000/9600000ms lifetimes depending on variant; no separate charm-specific NPC template.',
                    'TransformToPet defers9292AI switch through SetNewAiID; Character::MainLoop applies processor and CallInitBT next tick.',
                    'Runtime PetAiInit Lua sets original AI attack, chase threshold and prefer distance; old commented C++ initialization is not missing runtime behavior.',
                    'bfPetChase incorrectly assigns prefer distance to both local distances, overriding the chase threshold; PUBLIC_INTEGRATION.patch fixes only the redundant assignment.',
                    'Mage on_live_timer transforms pet back to wild NPC and restores low HP, rather than disappearing; validate natural expiry as conversion/back-to-NPC semantics.',
                    'Role PackUpPet/RecoverPet persist remaining frames/template/level/hp; do not assert every charm pet disappears permanently on relog or map change.'
                ],
                boundary_findings=[
                    'CRole::AddPet uses count<=capacity then writes array[count]; at capacity6 this is out of bounds. Normal charm graph has its own count guard, so ordinary reachability requires separate mixed-pet capacity evidence. Not included in this mage patch.'
                ],ws_verified=False,gui_verified=False)
    (HERE/'summon-audit.json').write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf8')
    print(json.dumps(dict(conversion_nodes=len(chains),mage_pet_levels=len(pet),ws_verified=False)))

if __name__=='__main__':main()

"""Validate typed native config references before loading them into the GS."""
from pathlib import Path
import json,re,struct,sys
from catalog import ROOT
from native_config import read_table
def main():
    candidate=Path(sys.argv[1]);errors=[];baseline_warnings=[]
    assert (candidate/'manifest.json').is_file(),'Candidate generation incomplete: manifest missing'
    def path(name):return candidate/name if (candidate/name).exists() else ROOT/'setting'/name
    def table(name):
        h,rs,e=read_table(path(name));return [dict(zip(h,r)) for r in rs if len(r)>=len(h)]
    blob=path('modifier_tree.mdf').read_bytes();tag,version,count=struct.unpack_from('<IIi',blob)
    assert (tag,version)==(0x46434b4d,4) and len(blob)==12+count*3236
    ns=[struct.unpack_from('<6i',blob,12+i*3236) for i in range(count)]
    source=Path(__file__).resolve().parents[2]/'NewServer/src/gameworld/attribute'
    rollback={}
    for kind,prefix in ((0,'char'),(1,'bullet'),(2,'missile')):
        cpp=(source/(prefix+'_modifier.cpp')).read_text(encoding='utf-8-sig')
        array=cpp.split('ModifierFunc g_'+prefix.capitalize()+'Modifier',1)[1]
        entries=re.findall(r'\{\s*(?:NULL|Modifier\w+_\w+),\s*(TRUE|FALSE)\s*\}',array)
        assert entries,(prefix,'modifier dispatch table missing')
        rollback[kind]={i for i,flag in enumerate(entries) if flag=='TRUE'}
    refs=0
    def check(index,kind,label,unchanged=False):
        nonlocal refs
        if not index:return
        refs+=1
        destination=baseline_warnings if unchanged else errors
        if index<0 or index>=count:destination.append([label,index,'out-of-range'])
        elif ns[index][0]!=kind:destination.append([label,index,'wrong-kind',ns[index][0],kind])
    for i in range(17047,count):
        kind,parent,yes,no,next,key=ns[i]
        if kind not in (0,1,2) or not 0<key<(270 if kind==0 else 144 if kind==1 else 24):errors.append(['function',i,kind,key])
        name=blob[12+i*3236+24:12+i*3236+152].split(b'\0')[0]
        if kind==0 and key==264 and not name.startswith(b'Sorcerer_'):errors.append(['private-dispatch-collision',i,264,'Sorcerer summon'])
        for to in (yes,no,next):check(to,kind,f'edge{i}')
        # Native _CheckConditionNode forbids rollback functions anywhere in
        # either conditional subtree, including that subtree's next chain.
        pending=[yes,no];seen=set()
        while pending:
            j=pending.pop()
            if not j or j in seen or not 0<=j<count:continue
            seen.add(j);child=ns[j]
            if child[5] in rollback.get(child[0],set()):errors.append(['conditional-rollback',i,j,child[0],child[5]])
            pending.extend(child[2:5])
    spell=table('spell.txt');aura=table('aura.txt');missile=table('missile.txt')
    character=['CasterCheckNode','TargetCheckNode','OnLearn','OnForget','OnEquip','OnUnEquip','OnPrepare','OnCast','OnBreak']+[f'OnExCast{i}' for i in range(1,6)]
    bullet=['OnBulletCreate','BeforeRoll','AfterRoll','BeforeEffect','AfterEffect']
    bh,br,be=read_table(ROOT/'setting/spell.txt')
    baseline={(r[bh.index('SpellCommonAttribute.ID')],r[bh.index('SpellCommonAttribute.RuneSlotID')]):dict(zip(bh,r)) for r in br if len(r)>=len(bh)}
    for row in spell:
        ident=row.get('SpellCommonAttribute.ID','')
        if not ident.isdigit():continue
        for kind,keys in ((0,character),(1,bullet)):
            for key in keys:
                field='SpellCommonAttribute.'+key;old=baseline.get((ident,row['SpellCommonAttribute.RuneSlotID']),{})
                check(int(row.get(field) or 0),kind,f'spell{ident}:{key}',old.get(field)==row.get(field))
    for name,rows,kind in [('aura',aura,0),('missile',missile,2)]:
        for row in rows:
            ident=row.get('TemplateID' if name=='aura' else 'ID','')
            if not ident.isdigit():continue
            for key,val in row.items():
                if key.startswith(('On','Before','After')) and key.endswith('ID') and val and val.lstrip('-').isdigit():check(int(val),kind,f'{name}{ident}:{key}')
    aids={int(r['TemplateID']) for r in aura if r.get('TemplateID','').isdigit()}
    mids={int(r['ID']) for r in missile if r.get('ID','').isdigit()}
    sids={int(r['SpellCommonAttribute.ID']) for r in spell if r.get('SpellCommonAttribute.ID','').isdigit()}
    for i in range(17047,count):
        kind,_,_,_,_,key=ns[i];at=12+i*3236
        def constant(j):
            off=at+152+j*1028
            if struct.unpack_from('<i',blob,off)[0]:return None
            raw=blob[off+4:off+1028].split(b'\0')[0].decode('ascii','replace')
            return int(raw) if raw.lstrip('-').isdigit() else None
        sets= aids if (kind==0 and key in (9,69)) or (kind==1 and key in (4,6)) or (kind==2 and key in (17,23)) else mids if kind==0 and key in (7,65) else sids if kind==0 and key==205 or kind==1 and key in (12,37,38,39) or kind==2 and key==1 else None
        value=constant(0)
        if sets is not None and value is not None and value not in sets:errors.append(['missing-template',i,kind,key,value])
        if kind==0 and key in (14,17):
            occasion,target=constant(0),constant(1)
            if occasion is not None and target is not None:check(target,1 if occasion<13 else 0,f'event{i}')
        if kind==1 and key==139:
            target=constant(0)
            if target is not None:check(target,0,f'character-bridge{i}')
        if kind==1 and key==140:
            for j in range(3):
                child=constant(j)
                if child and child not in sids:errors.append(['missing-rapid-child',i,child])
    # CTabFile strtol accepts metadata text as numeric0, and a failed AI
    # script can still leave the service READY. Check changed rows explicitly.
    ai_checked=npc_ai_checked=0
    if (candidate/'new_ai.txt').exists() or (candidate/'npc.txt').exists():
        ais={r['AIID']:r for r in table('new_ai.txt') if r.get('AIID','').isdigit()}
        ah,ar,_=read_table(ROOT/'setting/new_ai.txt')
        old_ais={r[ah.index('AIID')]:dict(zip(ah,r)) for r in ar if len(r)>=len(ah) and r[ah.index('AIID')].isdigit()}
        default=ais.get('0',{})
        for ident,row in ais.items():
            if row==old_ais.get(ident):continue
            ai_checked+=1
            for key,val in row.items():
                value=val or default.get(key,'0')
                if key in ('AIDescription','Head','ScriptName'):continue
                if value and not re.fullmatch(r'[+-]?\d+',value):errors.append(['invalid-ai-integer',ident,key,value])
                if key.endswith('Spell1') or key.endswith('Spell2') or key.endswith('Spell3') or key.endswith('Spell4') or key in ('CorpseSpell','DeadSpell','IdleSpell','ChaseSpell','EnterFightSpell'):
                    if value.isdigit() and int(value) and int(value) not in sids:errors.append(['missing-ai-spell',ident,key,value])
            script=row.get('ScriptName') or default.get('ScriptName','default')
            if not (ROOT/'script/newai'/script/'main.lua').is_file():errors.append(['missing-ai-script',ident,script])
        if (candidate/'npc.txt').exists():
            nh,nr,_=read_table(ROOT/'setting/npc.txt')
            old_npcs={r[nh.index('TemplateID')]:dict(zip(nh,r)) for r in nr if len(r)>=len(nh) and r[nh.index('TemplateID')].isdigit()}
            for row in table('npc.txt'):
                ident=row.get('TemplateID','')
                if not ident.isdigit() or row==old_npcs.get(ident):continue
                # NPC_DATA::ReadLine reads AIData; AIDataID is client metadata.
                ai=row.get('AIData','')
                npc_ai_checked+=1
                if ai and ai not in ais:errors.append(['missing-native-npc-ai',ident,ai])
    result={'success':not errors,'candidate':str(candidate),'nodes':count,'references_checked':refs,'ai_rows_checked':ai_checked,'npc_ai_refs_checked':npc_ai_checked,'errors':errors,'unchanged_baseline_warnings':baseline_warnings}
    (candidate/'validation.json').write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(result,ensure_ascii=True));return 0 if result['success'] else 1
if __name__=='__main__':sys.exit(main())

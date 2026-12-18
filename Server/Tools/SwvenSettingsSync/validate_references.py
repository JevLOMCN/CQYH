"""Differential dependency validation; prune only newly introduced invalid rows."""
import argparse,collections,json,re
from pathlib import Path
from audit_settings import table,sha
from stage_settings import key_for,KEYS,serialize

def load(root):
    result={}
    for p in Path(root).glob('*.txt'):
        try:result[p.name.lower()]={'path':p,**table(p)}
        except (ValueError,UnicodeError):pass
    return result
def domains(tables):
    def values(name,field):
        t=tables.get(name)
        if not t or field not in t['headers']:return set()
        ix=t['headers'].index(field);return {int(r[ix]) for r in t['rows'] if r[ix].isdigit()}
    return {'item':values('item.txt','ID')|values('item_armor.txt','ID'),'attribute':values('attribute.txt','AttributeID'),
            'npc':values('npc.txt','TemplateID'),'aura':values('aura.txt','TemplateID'),'scene':values('scene.txt','SceneID'),
            'spell':values('spell.txt','SpellCommonAttribute.ID'),'drop':values('drop_group.txt','DropGroupID'),
            'quest':values('quest.txt','QuestTempID')}
def refs(name,field):
    if field in ('ID','Index','TemplateID','SpellCommonAttribute.ID','AttributeID','SceneID','QuestTempID','DropGroupID'):return None
    if re.fullmatch(r'(?:CostItemID|ItemID|AwardItemID|RewardItemID|OfferItemID|TakeItemID|RequireItemID|NeedItemID)\d*',field) or field in ('RequireItem','ResultItem','ItemTemplateID','StartItem','FinishItem'):return 'item'
    if name=='drop_group.txt' and field=='Item':return 'item'
    if re.fullmatch(r'(?:AttrID|AttributeID|AttrTemplateNodeID|RandomAttribute)\d*',field):return 'attribute'
    if field in ('StartNPCNew','FinishNpcNew','FinishNPCNew','TalkNpcID','NpcTemplateID','DoodadTemplateID'):return 'npc' if field!='DoodadTemplateID' else None
    if re.fullmatch(r'(?:AuraID|BuffID|AwardBuffID|SoulAuraID)\d*',field):return 'aura'
    if field in ('StartNPCMap','TalkNpcMap','TargetMapID','SceneTemplateID','RequireMap','FinishMap'):return 'scene'
    if field in ('SpellID','ActiveSpellID','PassiveSpellID','SpellCommonAttribute.StrengthenSpellID'):return 'spell'
    if re.fullmatch(r'(?:DropGroupID|DropGroup)\d+',field):return 'drop'
    if field in ('AutoStartNextID','NeedQuestID','PreQuestID','PreviousQuestID'):return 'quest'
    return None
def row_key(name,t,row):
    keys=KEYS.get(name,[t['headers'][0]])
    if any(k not in t['headers'] for k in keys):keys=[t['headers'][0]]
    return tuple(row[t['headers'].index(k)] for k in keys)
def issues(tables):
    pools=domains(tables);result=[]
    for name,t in tables.items():
        fields=[(i,h,refs(name,h)) for i,h in enumerate(t['headers']) if refs(name,h)]
        for idx,row in enumerate(t['rows']):
            for i,field,kind in fields:
                v=row[i]
                if v.isdigit() and int(v)>0 and int(v) not in pools[kind]:
                    result.append({'table':name,'row':idx,'key':row_key(name,t,row),'field':field,'value':int(v),'target':kind})
    return result
def identity(issue):return issue['table'],tuple(issue['key']),issue['field'],issue['value'],issue['target']
def validate(baseline,candidate,out,prune=False):
    baseline=Path(baseline);candidate=Path(candidate);out=Path(out);out.mkdir(parents=True,exist_ok=True)
    before=load(baseline);old_issues=issues(before);old_set={identity(i) for i in old_issues};removed=[];restored=[];rounds=[]
    for _ in range(12):
        current=load(candidate);bad=[i for i in issues(current) if identity(i) not in old_set];rounds.append(len(bad))
        if not bad or not prune:break
        changes=collections.defaultdict(set)
        for i in bad:changes[i['table']].add(tuple(i['key']))
        touched=0
        for name,keys in changes.items():
            t=current[name];original=before.get(name);lookup=collections.defaultdict(list)
            if original:
                for row in original['rows']:lookup[row_key(name,original,row)].append(row)
            rows=[];seen=set()
            for row in t['rows']:
                key=row_key(name,t,row)
                if key not in keys:rows.append(row);continue
                if key in seen:continue
                seen.add(key)
                if key in lookup:
                    rows.extend(lookup[key]);restored.append({'table':name,'key':key,'reason':'new unresolved dependency'});touched+=1
                else:removed.append({'table':name,'key':key,'reason':'new row has unresolved dependency'});touched+=1
            t['rows']=rows;t['path'].write_bytes(serialize(t))
        if not touched:break
    current=load(candidate);all_bad=issues(current);introduced=[i for i in all_bad if identity(i) not in old_set]
    report={'baselineMissingReferences':len(old_issues),'candidateMissingReferences':len(all_bad),'introducedMissingReferences':len(introduced),
            'introduced':introduced,'baselineMissing':old_issues,'allCandidateMissing':all_bad,'rounds':rounds,
            'newRowsRemoved':removed,'existingRowsRestored':restored,'deployed':False,'validationScope':'explicit cross-table identities, not runtime behaviour'}
    (out/'references.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({k:report[k] for k in ['baselineMissingReferences','candidateMissingReferences','introducedMissingReferences','rounds']}))
    return report
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--baseline',required=True);p.add_argument('--candidate',required=True);p.add_argument('--output',required=True);p.add_argument('--prune',action='store_true');a=p.parse_args();r=validate(a.baseline,a.candidate,a.output,a.prune)
    if r['introducedMissingReferences']:raise SystemExit(1)

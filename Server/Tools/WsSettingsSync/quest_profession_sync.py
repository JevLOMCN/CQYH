"""Audit native quest profession coverage without changing tables or completion state."""
import argparse,json,re
from pathlib import Path
from sync_basics import load

NEUTRAL={'','0','-1'}
def audit(settings, max_playable_level=None):
    settings=Path(settings)
    level_source=None
    config=settings.parent.parent/'globalconfig/gameworldconfig.lua'
    if max_playable_level is None and config.is_file():
        match=re.search(r'\bnLevelLimit\s*=\s*(\d+)',config.read_text(encoding='utf-8-sig'))
        if match:
            max_playable_level=int(match.group(1));level_source=str(config)
    inactive=[]
    quests=[r for r in load((settings/'quest.txt').read_bytes())[2] if r['QuestTempID'].isdigit()]
    items={r['ID']:r for name in ('item.txt','item_armor.txt') for r in load((settings/name).read_bytes())[2]}
    gaps=[]
    for row in quests:
        if row.get('ClassLimit') not in ('7','6'):continue
        choices=[(k,v) for k,v in row.items() if k.startswith('SelectableAwardItem.SelectableAwardItemID') and v not in NEUTRAL]
        # Native completion checks the item RequireClass bit, even for unrestricted quest templates.
        if choices and not any('clsSorcerer' in items.get(v,{}).get('RequireClass','').split(',') for k,v in choices):
            entry={'quest':row['QuestTempID'],'name':row['QuestName'],'class':row.get('ClassLimit'),
                         'choices':[{'slot':int(k.rsplit('ID',1)[1]),'item':v,'classes':items.get(v,{}).get('RequireClass'),
                                     'missing_item':v not in items} for k,v in choices]}
            minimum=int(row.get('MinLevelLimit') or 0)
            if row.get('QuestType')=='10' and max_playable_level is not None and minimum>max_playable_level:
                entry.update(minimum_level=minimum,normal_level_upper_bound=max_playable_level,reason='Original guide is outside the configured playable level range; no invented seventh reward')
                inactive.append(entry)
            else:gaps.append(entry)
    intro=[]
    for row in quests:
        if row['QuestTempID'] in ('1441','1442','1443','1452'):
            intro.append({k:row.get(k) for k in ('QuestTempID','QuestName','PreQuestTempID1','AutoStartNextID','StartNPCNew','FinishNpcNew','CheckVar.CheckVarType1','CheckVar.CheckVarID1','CheckVar.CheckVarCnt1')})
    return {'observation':'Static table/source audit; no runtime execution claimed','sorcerer_selectable_reward_gaps':gaps,'inactive_guide_reward_records':inactive,'normal_level_upper_bound':max_playable_level,'level_limit_source':level_source,
            'intro':intro,'changes_applied':False,'unsupported_functionality':['QuestType12 life quests','Repeat IDs >=10000256'],
            'runtime_test':['Fresh class6: accept1441, talk6683, submit1441; accept1442, talk6684, submit1442',
                            'Accept1443; before weapon equip submission must fail; equip99900199, observe client var1 bit22 and submit',
                            'Continue1445..1452 with normal prerequisites; verify selectable reward UI and class6 eligibility before submitting1452'],
            'repair_policy':'Do not relax ClassLimit, set completed variables, or infer seventh rewards from six-class symmetry; require client-authoritative quest reward or explicit reviewed mapping.'}

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--settings',required=True);p.add_argument('--output',required=True)
    p.add_argument('--max-playable-level',type=int)
    a=p.parse_args();result=audit(a.settings,a.max_playable_level);Path(a.output).write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({'sorcerer_reward_gaps':len(result['sorcerer_selectable_reward_gaps']),'changes_applied':False}))

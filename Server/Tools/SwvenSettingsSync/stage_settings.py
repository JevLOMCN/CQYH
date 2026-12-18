"""Schema-aware swven alignment, preserving native execution graphs and scripts.

Explicit candidate only: unsupported rows/fields are recorded, never invented.
"""
from __future__ import annotations
import argparse,collections,csv,io,json,re,shutil
from pathlib import Path
from audit_settings import table,sha,decode

KEYS={
 'item.txt':['ID'],'item_armor.txt':['ID'],'attribute.txt':['AttributeID'],
 'spell.txt':['Index'],'aura.txt':['TemplateID'],'npc.txt':['TemplateID'],
 'scene.txt':['SceneID'],'attributes1.txt':['Class','Level'],'attributes2.txt':['Class','AttrName'],
 'blood.txt':['Page','Slot','Number'],'circle_quest.txt':['CircleID','GroupID','Level','CircleNum'],
 'gamble.txt':['EquipType','GambleType','GambleLevel'],'guild_achi_cdtn.txt':['CdtnType','Pos'],
 'guild_activity.txt':['Type','Level'],'guild_building.txt':['ID','Level'],'guild_welfare.txt':['ID','Level'],
 'refine_attr.txt':['RefineLevel','Class','NormalEquipSlot'],
 'spell_progress.txt':['SpellID','RuneSlot','Level'],'spell_var.txt':['ID','RuneSlotID','Level'],
 'drop_group.txt':['DropGroupID','Item'],'quest.txt':['QuestTempID'],'missile.txt':['ID'],
 'rune.txt':['RuneID'],'doodad.txt':['ID'],'doodad_drop_data.txt':['DoodadTemplateID','SceneDifficultyClient'],
}
BLOCKED_TABLES={
 'shop.txt':'Client export contains only ForceBind/FitClass/ConfirmBuy, without shop/item keys or prices.',
 'dungeon.txt':'New ID_Difficulty identities do not match native SceneID; no proven instance mapping.',
 'checkin.txt':'New Day+Type reward sets require a type-aware backend; native table is keyed only by Day.',
}
PROTECT={'Script','NPCScriptName','PackageFolder','AIData','AIDataID','Pattern','ForceID','ConfigName','OnCreate','OnEnter','OnLeave'}
TABLE_PROTECT={
 'attribute.txt':{'Param3'},
 'spell.txt':{'SpellCommonAttribute.ID','SpellCommonAttribute.RuneSlotID','SpellCommonAttribute.Class','SpellCommonAttribute.StrengthenSpellID'},
 'npc.txt':{'Level','GroupID','ServerSpawnTime','ReviveTime','CorpseTime','RespawnTimeMin','RespawnTimeMax'},
 'scene.txt':{'Type','Script','ConfigName','InitLineCount','MaxLineCount','MapID','FinishTarget'},
}
ADD_ALLOWED={'item.txt','item_armor.txt','attribute.txt','spell_var.txt','spell_progress.txt','missile.txt','black_market.txt','drop_group.txt','kill_npc_quest.txt','doodad_drop_data.txt'}

def key_for(name,source,target):
    keys=KEYS.get(name,[target['headers'][0]])
    if any(k not in source['headers'] or k not in target['headers'] for k in keys):return None
    return keys
def group(t,keys):
    ix=[t['headers'].index(k) for k in keys];result=collections.defaultdict(list)
    for row in t['rows']:
        key=tuple(row[i] for i in ix)
        if any(k.lstrip('-').isdigit() and int(k)<0 for k in key):continue
        result[key].append(row)
    return result
def serialize(t):
    # Native CTabFile does not unquote CSV: emit exact tab fields, escaping line breaks explicitly.
    def cell(v):return v.replace('\r\n','<Br>').replace('\n','<Br>').replace('\r','<Br>').replace('\t',' ')
    rows=[t['headers']]+t['preamble']+t['rows']
    return ('\r\n'.join('\t'.join(cell(v) for v in row) for row in rows)+'\r\n').encode(t['encoding'])

def build(client,common,out):
    client=Path(client).resolve();common=Path(common).resolve();out=Path(out).resolve()
    if out.exists():raise ValueError('Use a fresh output directory')
    if any(out==p or out.is_relative_to(p) or p.is_relative_to(out) for p in [client,common]):raise ValueError('Input/output overlap')
    out.mkdir(parents=True);settings=common/'setting';candidate=out/'commonconfig';candidate.mkdir()
    shutil.copytree(settings,candidate/'setting');shutil.copytree(common/'script',candidate/'script')
    sources={p.name.lower():p for p in client.glob('*.txt')};targets={p.name.lower():p for p in settings.glob('*.txt')}
    old={};new={};reports=[];changes=[]
    for name,p in targets.items():
        try:old[name]=table(p)
        except (ValueError,UnicodeError):pass
    # Enum safety is grounded in currently loaded native values, not arbitrary replacement defaults.
    native_symbols=set()
    for t in old.values():
        for row in t['rows']:
            for v in row:
                if len(v)<256:native_symbols.update(re.findall(r'\b(?:ITEMTYPE_|ITEMSUBTYPE_|ARMORTYPE_|WEAPONTYPE_|DURTYPE_|cat|cmi_|cls)[A-Za-z0-9_]+\b',v))
    native_scripts=set()
    for p in (common/'script').rglob('*'):
        if p.is_file() and p.suffix in ('.lua','.lh'):
            try:native_scripts.update(re.findall(r'\bfunction\s+([A-Za-z_][A-Za-z0-9_]*)',decode(p.read_bytes())[0]))
            except (ValueError,UnicodeError):pass
    for name,p in sorted(targets.items()):
        rec={'file':p.name,'sourcePresent':name in sources,'status':'server_logic_retained','blocked':[],'newRows':[],'fields':[]}
        reports.append(rec)
        if name not in old:rec['reason']='Non-table native extension or auxiliary file';continue
        native=old[name];new[name]={**native,'rows':[r.copy() for r in native['rows']]}
        if name not in sources:rec['reason']='No new-client table; retained native logic';continue
        try:source=table(sources[name],client=True)
        except (ValueError,UnicodeError) as e:rec['reason']='Client table stripped/empty: '+str(e);continue
        rec['clientRows']=len(source['rows']);rec['serverRows']=len(native['rows'])
        if name in BLOCKED_TABLES:rec.update(status='requires_backend_mapping',reason=BLOCKED_TABLES[name]);continue
        keys=key_for(name,source,native)
        if not keys:rec.update(status='requires_key_mapping',reason='No proven shared native key');continue
        rec['keys']=keys;sg=group(source,keys);tg=group(native,keys);th=native['headers'];sh=source['headers'];si={h:i for i,h in enumerate(sh)}
        protected=PROTECT|TABLE_PROTECT.get(name,set())|set(keys)
        for t in [source,native]:
            if t['preamble']:protected|={h for h,scope in zip(t['headers'],t['preamble'][0]) if scope in ('Server','N/A')}
        protected|={h for h in th if re.search(r'(?:\.On(?:Learn|Forget|Equip|UnEquip|Prepare|Cast|Break|BulletCreate|ExCast|Charged)|CheckNode|OnAppendID|OnRemoveID|BeforeStackID|AfterStackID|OnTimeupID|OnDispelID|OnEx[12]ID)$',h)}
        fields=[h for h in th if h in si and h not in protected]
        rec['fields']=[{'name':h,'policy':'native_execution_retained' if h in protected else 'client_shared' if h in si else 'server_only_retained'} for h in th]
        rec['clientOnlyFields']=[h for h in sh if h not in th]
        updated=0
        for row_index,row in enumerate(native['rows']):
            key=tuple(row[th.index(k)] for k in keys);srows=sg.get(key,[])
            if not srows:continue
            unique={tuple(r) for r in srows}
            if len(unique)!=1 or len(tg[key])!=1:
                rec['blocked'].append({'key':key,'reason':'Ambiguous duplicate source/native identity'});continue
            src=srows[0];dst=row.copy();edits=[]
            unsupported=[]
            for field in fields:
                value=src[si[field]]
                tokens=set(re.findall(r'\b(?:ITEMTYPE_|ITEMSUBTYPE_|ARMORTYPE_|WEAPONTYPE_|DURTYPE_|cat|cmi_|cls)[A-Za-z0-9_]+\b',value))
                if tokens-native_symbols:unsupported.append({'field':field,'value':value,'symbols':sorted(tokens-native_symbols)})
            if unsupported:
                # Key/parameter or Variable/Value pairs are atomic. Never retain an old
                # enum while importing the new enum's incompatible parameters.
                rec['blocked'].append({'key':key,'reason':'Unsupported native enum; complete native row retained','fields':unsupported})
                continue
            for field in fields:
                value=src[si[field]]
                if value=='':continue # stripped/default cells do not erase native state
                tokens=set(re.findall(r'\b(?:ITEMTYPE_|ITEMSUBTYPE_|ARMORTYPE_|WEAPONTYPE_|DURTYPE_|cat|cmi_|cls)[A-Za-z0-9_]+\b',value))
                if tokens-native_symbols:
                    rec['blocked'].append({'key':key,'field':field,'reason':'Unsupported native enum','value':value});continue
                if name=='item_armor.txt' and field=='DurType' and value!='DURTYPE_EQUIP':continue
                at=th.index(field)
                if value!=dst[at]:edits.append({'field':field,'before':dst[at],'after':value});dst[at]=value
            if edits:
                new[name]['rows'][row_index]=dst;changes.append({'table':p.name,'key':key,'changes':edits});updated+=len(edits)
        existing=set(tg)
        for key,srows in sg.items():
            if key in existing:continue
            src=srows[0];record={'key':key,'status':'requires_native_implementation'}
            if name=='real_money_shop.txt':record['reason']='Client has no CurrentPrice/OriginalPrice/ItemCount; never synthesize free products'
            if name=='soul.txt':record['reason']='New secondary attributes and upgrade-price/count fields need explicit native support'
            if name in ADD_ALLOWED and len({tuple(r) for r in srows})==1:
                unknown=set()
                for v in src:
                    if len(v)<256:unknown|=set(re.findall(r'\b(?:ITEMTYPE_|ITEMSUBTYPE_|ARMORTYPE_|WEAPONTYPE_|DURTYPE_|cat|cmi_|cls)[A-Za-z0-9_]+\b',v))-native_symbols
                script=src[si['Script']] if 'Script' in si else ''
                if not unknown and (not script or script in native_scripts):
                    # New drop members inherit ONLY the native policy of their own group,
                    # never an arbitrary creature/item row or a Server metadata line.
                    policy={}
                    if name=='drop_group.txt':
                        group_index=th.index('DropGroupID')
                        group_rows=[r for r in native['rows'] if r[group_index]==key[0]]
                        if group_rows:
                            for at,h in enumerate(th):
                                values={r[at] for r in group_rows}
                                if h not in si and len(values)==1:policy[h]=next(iter(values))
                    dst=[src[si[h]] if h in si else policy.get(h,'') for h in th]
                    if name=='item_armor.txt':dst[th.index('DurType')]='DURTYPE_EQUIP'
                    if 'Script' in th:dst[th.index('Script')]=script
                    new[name]['rows'].append(dst);record['status']='candidate_added_requires_reference_validation'
                else:record.update(reason='Unknown enum or item script',unknownEnums=sorted(unknown),script=script)
            rec['newRows'].append(record)
        rec.update(status='candidate_generated',changedCells=updated,matchedRows=sum(k in sg for k in tg),candidateRows=len(new[name]['rows']))
    for name,t in new.items():
        if t['rows']!=old[name]['rows']:
            raw=serialize(t);target=candidate/'setting'/targets[name].name;target.write_bytes(raw)
            check=table(target)
            if check['badRows']:raise ValueError('Native TSV row shape invalid: '+name)
    resource_rows=[]
    for p in sorted(client.iterdir()):
        if p.is_file():resource_rows.append({'file':p.name,'policy':'shared_table_audited' if p.name.lower() in targets else 'client_only_resource_not_server_setting','sha256':sha(p.read_bytes())})
    preserved=[]
    for p in sorted(common.rglob('*')):
        if p.is_file() and not p.is_relative_to(settings):preserved.append({'path':p.relative_to(common).as_posix(),'sha256':sha(p.read_bytes()),'policy':'native_logic_geometry_or_auxiliary_preserved'})
    (out/'alignment.json').write_text(json.dumps({'client':str(client),'native':str(common),'output':str(candidate),'deployed':False,'fully_aligned':False,'tables':reports,'clientResources':resource_rows,'nativePreserved':preserved,'changedCells':sum(r.get('changedCells',0) for r in reports)},ensure_ascii=False,indent=2),encoding='utf-8')
    (out/'cell-changes.json').write_text(json.dumps(changes,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({'tables':len(reports),'changedTables':sum(bool(r.get('changedCells') or any(v['status'].startswith('candidate_added') for v in r['newRows'])) for r in reports),'changedCells':sum(r.get('changedCells',0) for r in reports),'newRowsStaged':sum(v['status'].startswith('candidate_added') for r in reports for v in r['newRows']),'newRowsUnresolved':sum(not v['status'].startswith('candidate_added') for r in reports for v in r['newRows']),'deployed':False},ensure_ascii=False))
    return out
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--client',required=True);p.add_argument('--commonconfig',required=True);p.add_argument('--output',required=True);a=p.parse_args();build(a.client,a.commonconfig,a.output)

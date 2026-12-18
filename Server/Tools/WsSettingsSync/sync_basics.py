"""Stage client-authoritative item/quest fields without replacing skill graphs.

Deployment is separate. Every skipped row and unsupported server field is retained
in the report; empty client-only exports never erase working server scripts.
"""
import argparse, csv, io, json, re, sys
from collections import Counter
from pathlib import Path
import ws_settings_sync as crypto

CLASSES = {'clsWarrior','clsMage','clsRogue','clsArcher','clsTaoist','clsSpear'}

def seven_classes(value):
    parts = {p.strip() for p in value.split(',') if p.strip()}
    return value+',clsSorcerer' if parts == CLASSES else value

def load(raw):
    text, encoding = crypto.decode_text(raw)
    rows = list(csv.reader(io.StringIO(text), delimiter='\t'))
    header=rows.pop(0); prefix=[]
    key=next((header.index(k) for k in ('ID','QuestTempID','GroupID','TemplateID','SceneID') if k in header),0)
    while rows and not rows[0][key].lstrip('-').isdigit(): prefix.append(rows.pop(0))
    records=[dict(zip(header,r)) for r in rows if r and any(r)]
    return header,prefix,records,encoding

def dump(table):
    header,prefix,rows,encoding=table
    def cell(v): return str(v).replace('\r\n','<Br>').replace('\n','<Br>').replace('\r','<Br>').replace('\t',' ')
    text=io.StringIO(newline='');writer=csv.writer(text,delimiter='\t',lineterminator='\r\n')
    writer.writerow(header);writer.writerows([[cell(v) for v in r] for r in prefix])
    writer.writerows([[cell(r.get(h,'')) for h in header] for r in rows])
    return text.getvalue().encode(encoding)

def stage(client,server,output,keyfile,defines):
    client,server,output=map(lambda p:Path(p).resolve(),(client,server,output))
    crypto.reject_overlap(output,[client,server]);output.mkdir(parents=True,exist_ok=True)
    (output/'server').mkdir(exist_ok=True);(output/'client').mkdir(exist_ok=True)
    tables=crypto.load_tables(Path(keyfile),None)
    inverse=[bytes(row.index(i) for i in range(256)) for row in tables]
    enum_text=Path(defines).read_text(encoding='utf-8-sig')
    enums=set(re.findall(r'\b(?:ITEMTYPE|ITEMSUBTYPE|ITEMSUBSUBTYPE|DURTYPE|ARMORTYPE|WEAPONTYPE)_\w+',enum_text))
    report={'skill_event_graphs_modified':False,'tables':{},'client_classes':{}}
    npc_ids={r.get('TemplateID') for r in load((server/'npc.txt').read_bytes())[2]}
    aura_ids={r.get('TemplateID') for r in load((server/'aura.txt').read_bytes())[2]}
    staged_item_ids=set()
    for name in ('item.txt','item_armor.txt','quest.txt','quest_reward.txt','kill_npc_quest.txt'):
        if not (client/name).exists() or not (server/name).exists():continue
        text,_,mode=crypto.source_text((client/name).read_bytes(),tables)
        source=load(text.encode('utf-8-sig'));target=load((server/name).read_bytes())
        sh,_,srows,_=source;th,tp,trows,enc=target
        key='QuestTempID' if name=='quest.txt' else 'GroupID' if name=='quest_reward.txt' else th[0]
        by_id={};conflicts=set()
        for row in srows:
            identifier=row.get(key)
            if identifier in by_id and by_id[identifier]!=row:conflicts.add(identifier)
            else:by_id[identifier]=row
        for identifier in conflicts:by_id.pop(identifier,None)
        changes=[];added=[];blocked=[{'id':i,'reason':'conflicting client rows; native row retained'} for i in sorted(conflicts)];seen=set()
        for row in trows:
            identifier=row.get(key);seen.add(identifier);new=by_id.get(identifier)
            if not new:continue
            edited=[]
            for field in th:
                value=new.get(field,'')
                if not value:continue # client Server-scope blanks are not authoritative
                if field in ('Type','SubType','SubSubType','DurType') and not value.isdigit() and value not in enums:
                    blocked.append({'id':identifier,'field':field,'reason':'existing native enum retained','value':value});continue
                if name=='item_armor.txt' and field=='DurType' and value!='DURTYPE_EQUIP':
                    blocked.append({'id':identifier,'field':field,'reason':'native equipment durability retained'});continue
                if field=='RequireClass':value=seven_classes(value)
                if row.get(field,'')!=value:row[field]=value;edited.append(field)
            if edited:changes.append({'id':identifier,'fields':edited})
        for identifier,new in by_id.items():
            if identifier in seen or not identifier.lstrip('-').isdigit() or int(identifier)<=0:continue
            # Item enums are parsed as native Lua constants; absent constants
            # would otherwise make startup fail or silently become type0.
            unknown=[new.get(f) for f in ('Type','SubType','SubSubType','DurType')
                     if new.get(f) and not new[f].isdigit() and new[f] not in enums]
            if unknown:blocked.append({'id':identifier,'reason':'unknown native item enum','values':unknown});continue
            if name=='item_armor.txt' and new.get('DurType')!='DURTYPE_EQUIP':
                blocked.append({'id':identifier,'reason':'native equipment loader requires DURTYPE_EQUIP'});continue
            if name=='quest.txt':
                qid=int(identifier);kind=int(new.get('QuestType') or 0)
                # Keep all existing DB bitset and repeat-count boundaries.
                supported=(0<qid<2048 or (2048<=qid<3072 and kind==11)
                           or (4096<=qid<5120 and kind==4) or (5120<=qid<6144 and kind==3)
                           or (10000000<=qid<10000256 and kind==2)) and kind<12
                missing=[]
                for field in ('StartNPCNew','FinishNpcNew','TalkNpcID'):
                    if new.get(field) not in ('','0',None) and new[field] not in npc_ids:missing.append(field+'='+new[field])
                for field,value in new.items():
                    if ('ItemID' in field or field in ('StartItem','FinishItem')) and value not in ('','0','-1') and value not in staged_item_ids:
                        missing.append(field+'='+value)
                for field in ('BuffLimit','CheckBuff','OfferBuff','AwardBuff'):
                    if new.get(field) not in ('','0',None) and new[field] not in aura_ids:missing.append(field+'='+new[field])
                if not supported or missing:
                    blocked.append({'id':identifier,'reason':'quest DB boundary/type or missing dependencies','dependencies':missing});continue
            if name not in ('item.txt','item_armor.txt'):
                if name!='quest.txt':
                    blocked.append({'id':identifier,'reason':'new reward/drop key requires reference validation'});continue
            row={field:new.get(field,'') for field in th}
            row['RequireClass']=seven_classes(row.get('RequireClass',''))
            # New templates inherit only neutral bookkeeping defaults, never
            # another item's use script, spell or random attribute pool.
            for field,value in (('Storage','1'),('Log','1'),('Stat','1'),('PlayerDropTime','240')):
                if field in row and not row[field]:row[field]=value
            trows.append(row);added.append(identifier)
        for row in trows:
            if 'RequireClass' in row:row['RequireClass']=seven_classes(row['RequireClass'])
        (output/'server'/name).write_bytes(dump((th,tp,trows,enc)))
        if name in ('item.txt','item_armor.txt'):staged_item_ids.update(r['ID'] for r in trows)
        report['tables'][name]={'client_mode':mode,'client_rows':len(srows),'server_rows_after':len(trows),
            'changed_existing':changes,'added':added,'blocked':blocked,
            'client_only_columns':[h for h in sh if h not in th]}
    # Patch both normal and fast tables: the engine can select either loader.
    for name in ('item.txt','item_fast.txt','item_armor.txt','item_armor_fast.txt'):
        path=client/name
        if not path.exists():continue
        text,encoding,mode=crypto.source_text(path.read_bytes(),tables)
        header,prefix,rows,_=load(text.encode(encoding));count=0
        for row in rows:
            old=row.get('RequireClass','');new=seven_classes(old)
            if old!=new:row['RequireClass']=new;count+=1
        raw=dump((header,prefix,rows,encoding))
        if mode=='ws-positional':raw=crypto.decrypt(raw,inverse)
        (output/'client'/name).write_bytes(raw)
        report['client_classes'][name]=count
    (output/'report.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    return report

if __name__=='__main__':
    p=argparse.ArgumentParser()
    for name in ('client','server','output','keys','defines'):p.add_argument('--'+name,required=True)
    a=p.parse_args();r=stage(a.client,a.server,a.output,a.keys,a.defines)
    print(json.dumps({'tables':{n:{k:len(v[k]) for k in ('changed_existing','added','blocked')} for n,v in r['tables'].items()},
                      'client_classes':r['client_classes'],'skill_event_graphs_modified':False},ensure_ascii=False))

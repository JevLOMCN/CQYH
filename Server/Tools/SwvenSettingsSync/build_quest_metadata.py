"""Rebuild quest routes from the selected swven GMI, not a historical client."""
from pathlib import Path
import argparse,csv,io,json,re,sys,collections
from audit_settings import table,sha,decode
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'WsSettingsSync'))
import ws_quest_teleport_index as q
import ws_quest_locations as locations
import ws_quest_navigation as navigation

def catalog(export):
    text=Path(export).read_text(encoding='utf-8-sig');section='';map_id=0;points=[];volumes=[];volume=None
    def flush():
        nonlocal volume
        if volume:
            volume['quests']=sorted(set(x for x in volume['quests'] if x>0));volumes.append(volume);volume=None
    for line in text.splitlines():
        if line.startswith('PROP '):
            flush();section='point' if line.startswith('PROP NaviPointInfoList ') else 'volume' if line.startswith('PROP QuestVolumeInfoList ') else ''
        if not section:continue
        if m:=re.search(r'MapID=(\d+), Infos=',line):flush();map_id=int(m[1])
        if section=='point':
            m=re.search(r'Name=([^,]*), DisplayName=.*?, IsShowOnUI=.*?, Position=X:([-\d.]+),Y:([-\d.]+),Z:([-\d.]+), RedirectLoc=X:([-\d.]+),Y:([-\d.]+),Z:([-\d.]+)',line)
            if m:points.append({'map':map_id,'name':m[1],'position':list(map(float,m.group(2,3,4))),'redirect':list(map(float,m.group(5,6,7)))})
        else:
            m=re.search(r'MapID=(\d+), Name=([^,]+), Position=X:([-\d.]+),Y:([-\d.]+),Z:([-\d.]+), Quests=\[0\] (\d+)',line)
            if m:flush();volume={'map':int(m[1]),'name':m[2],'position':list(map(float,m.group(3,4,5))),'quests':[int(m[6])]}
            elif volume and (m:=re.fullmatch(r'\[\d+\] (\d+)',line)):volume['quests'].append(int(m[1]))
    flush();groups=collections.defaultdict(list)
    for p in points:groups[p['map'],p['name']].append(p)
    ambiguous=[{'map':k[0],'name':k[1],'positions':[p['position'] for p in rows]} for k,rows in groups.items() if k[1] and len({tuple(p['position']) for p in rows})>1]
    conflicts={(r['map'],r['name']) for r in ambiguous}
    return {'source_sha256':text.splitlines()[0].split('=',1)[1].lower(),'points':[p for p in points if (p['map'],p['name']) not in conflicts],'volumes':volumes,'ambiguousPoints':ambiguous}

def native_aware_quest_table(text):
    lines=text.splitlines();quoted=bool(lines and lines[0].lstrip('\ufeff').startswith('QuestTempID\t'))
    records=list(csv.reader(io.StringIO(text),delimiter='\t')) if quoted else [line.split('\t') for line in lines]
    h=records[0];h[0]=h[0].lstrip('\ufeff');ix=h.index('QuestTempID');result={};conflicts=set()
    for row in records[1:]:
        if len(row)<=ix or not row[ix].isdigit() or int(row[ix])<=0:continue
        n=int(row[ix]);value=dict(zip(h,row))
        if n in result and result[n]!=value:conflicts.add(n)
        else:result[n]=value
    for n in conflicts:result.pop(n,None)
    return result,conflicts

def build(client,common,export,out):
    client=Path(client);common=Path(common);out=Path(out);out.mkdir(parents=True,exist_ok=True)
    data=catalog(export);cat=out/'quest_navigation_catalog.json';cat.write_text(json.dumps(data,ensure_ascii=False,indent=2),encoding='utf-8')
    ref=out/'reference';ref.mkdir(exist_ok=True)
    for n in ['quest.txt','quest_doodad.txt']:
        p=client/n
        if p.exists():(ref/n).write_text(decode(p.read_bytes())[0],encoding='utf-8-sig')
    skipped=[]
    def supported_quest_table(text):
        rows,conflicts=native_aware_quest_table(text)
        if text.lstrip('\ufeff').startswith('QuestTempID\t'):
            for quest,row in list(rows.items()):
                bad=[field for field in ('QuestTeleportCan','QuestTeleportCostID','QuestTeleportCostCnt') if not re.fullmatch(r'-?\d+',(row.get(field) or '0').strip())]
                if bad:skipped.append({'quest':quest,'reason':'Client uses multi-valued teleport costs unsupported by the retained native backend','fields':bad});rows.pop(quest)
        return rows,conflicts
    q.table=supported_quest_table
    # Inputs here were already decrypted with the six-table swven cipher.
    # Do not send quest_doodad's QuestId header into the old positional decoder.
    def plaintext_client(raw,unused_keys):
        text=decode(raw)[0]
        if not text.splitlines() or '\t' not in text.splitlines()[0]:raise ValueError('Expected exported plaintext TSV')
        return text
    q.read_client=plaintext_client
    server=common/'setting/quest.txt';client_quest=ref/'quest.txt'
    result={'catalogPoints':len(data['points']),'catalogVolumes':len(data['volumes']),'deployed':False}
    q.build(client_quest,server,out/'ws_quest_teleports.txt',None,out/'quest_teleport_report.json')
    result['teleport']=q.validate(client_quest,server,out/'ws_quest_teleports.txt')
    for label,fn,name in [('locations',locations.build,'ws_quest_locations.txt'),('navigation',navigation.build,'ws_quest_navigation.txt')]:
        try:
            report=fn(client_quest,server,cat,out/name,None,common,preserve_legacy_veteran=False) if label=='locations' else fn(client_quest,server,cat,common,None,out/name,preserve_legacy_veteran=False)
            result[label]={'status':'generated','records':len(report.get('records',[])),'blocked':len(report.get('blocked',report.get('missing',[])))}
        except (ValueError,KeyError,FileNotFoundError,AssertionError) as e:result[label]={'status':'blocked','reason':str(e)}
    result['incompatibleClientQuests']=[dict(t) for t in {r['quest']:r for r in skipped}.values()]
    (out/'quest-sidecars.json').write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8');print(json.dumps({k:v for k,v in result.items() if k!='incompatibleClientQuests'},ensure_ascii=False));return result
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--client',required=True);p.add_argument('--commonconfig',required=True);p.add_argument('--export',required=True);p.add_argument('--output',required=True);a=p.parse_args();build(a.client,a.commonconfig,a.export,a.output)

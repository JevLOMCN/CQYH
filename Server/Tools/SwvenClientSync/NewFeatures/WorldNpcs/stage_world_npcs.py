"""Create an append-only NPC candidate from authored GMI points; never deploy.

Only unconditionally visible NPCs on existing ordinary/static line maps qualify.
Inactive SCN points, dynamic scenes, version-gated actors and user-hidden actors
are reported separately. Existing records and every non-single-spawn block stay
byte-identical. New templates use a real, stationary server AI, never metadata.
"""
from pathlib import Path
import argparse,collections,hashlib,json,math,re,struct,sys

REPO=Path(__file__).resolve().parents[5]
sys.path.insert(0,str(REPO/'Server/Tools/SwvenSettingsSync'))
sys.path.insert(0,str(REPO/'Server/Tools/WorldServiceFix'))
sys.path.insert(0,str(REPO/'Server/Tools/TalentAudit'))
from audit_settings import table
from audit_world_services import scn
from append_records import append_records

def sha(raw):return hashlib.sha256(raw).hexdigest().upper()
def rows(path,client=False):
    t=table(path,client);return t,{r[t['headers'].index('TemplateID')]:dict(zip(t['headers'],r)) for r in t['rows'] if r[t['headers'].index('TemplateID')].isdigit()}

class Terrain:
    def __init__(self,path):
        self.path=path;self.raw=path.read_bytes();self.sha256=sha(self.raw)
        _,version,self.mx,self.my,count=struct.unpack_from('<IIiiI',self.raw)
        if version!=10:raise ValueError('PHX version '+str(version)+' is not supported')
        at=20+256*36;self.zones={}
        for _ in range(count):
            zx,zy=struct.unpack_from('<HH',self.raw,at);n=struct.unpack_from('<i',self.raw,at+36)[0]
            if n<0 or at+97+16*(n+1)>len(self.raw):raise ValueError('PHX zone boundary')
            self.zones[zx,zy]=(at,n);at+=97+16*(n+1)
        if at!=len(self.raw):raise ValueError('PHX trailing boundary')
    def ground(self,x,y):
        cell=(x//128,y//128);zone=self.zones.get((x//512,y//512))
        if zone is None:raise ValueError('authored position has no PHX zone')
        at,n=zone;index=struct.unpack_from('<H',self.raw,at+4+2*((cell[0]%4)*4+cell[1]%4))[0]
        if index>n:raise ValueError('PHX cell index outside zone')
        first,_,_,last=struct.unpack_from('<4I',self.raw,at+97+16*index)
        if first&(1<<23) or last&(1<<28):raise ValueError('authored PHX cell is blocked')
        return (last&4095)*16

def append_scn(raw,records):
    tag,version,count=struct.unpack_from('<IIi',raw);assert version==12
    blocks=[]
    for i in range(count):
        kind,size,at=struct.unpack_from('<iii',raw,12+i*12)
        assert at>=12+count*12 and at+size<=len(raw)
        blocks.append((kind,size,at,12+i*12))
    singles=[v for v in blocks if v[0]==1];assert len(singles)==1
    _,size,offset,header=singles[0];n=struct.unpack_from('<i',raw,offset)[0]
    assert size==4+n*148 and all(len(r)==148 for r in records)
    tail=b''.join(records);insertion=offset+size;out=bytearray(raw[:insertion]+tail+raw[insertion:])
    struct.pack_into('<i',out,offset,n+len(records));struct.pack_into('<i',out,header+4,size+len(tail))
    for kind,block_size,at,desc in blocks:
        new_at=at+(len(tail) if at>=insertion else 0)
        if new_at!=at:struct.pack_into('<i',out,desc+8,new_at)
        if desc!=header:assert out[new_at:new_at+block_size]==raw[at:at+block_size]
    assert out[offset+4:offset+size]==raw[offset+4:offset+size]
    assert len(out)==len(raw)+len(tail)
    return bytes(out)

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--runtime',type=Path,default=Path(r'D:\1.05\releases\ws-release-20261201-v2\runtime\bin\commonconfig'))
    parser.add_argument('--audit',type=Path,default=Path(r'D:\1.05\compat-audit-20261211\new-features\world\audit.json'))
    parser.add_argument('--output',type=Path,required=True);args=parser.parse_args();base=args.runtime;out=args.output
    if out.exists() and any(out.iterdir()):raise ValueError('Candidate directory must be empty; never overwrite an earlier manifest')
    out.mkdir(parents=True,exist_ok=True)
    source=json.loads(args.audit.read_text(encoding='utf8'));npc_table,npcs=rows(base/'setting/npc.txt')
    scene_table=table(base/'setting/scene.txt');maps={int(r[scene_table['headers'].index('SceneID')]):dict(zip(scene_table['headers'],r)) for r in scene_table['rows'] if r[scene_table['headers'].index('SceneID')].isdigit()}
    ai_table=table(base/'setting/new_ai.txt');ai_rows={int(r[ai_table['headers'].index('AIID')]):dict(zip(ai_table['headers'],r)) for r in ai_table['rows'] if r[ai_table['headers'].index('AIID')].isdigit()}
    donor_ai=ai_rows[6155];assert donor_ai['ScriptName']=='default' and (base/'script/newai/default/main.lua').is_file()
    defaults=ai_rows[0];assert defaults.get('ScriptName')=='default'
    native_donor=npcs['6155'];assert native_donor['Pattern']=='100'
    referenced_ai={int(r.get('AIData')or 0) for r in npcs.values()}
    common_ai=next(i for i in range(9700,10000) if i not in ai_rows and i not in referenced_ai)
    new_ai=dict(donor_ai);new_ai.update(AIID=str(common_ai),AIDescription='Swven authored ordinary NPC stationary',Head='WS',ScriptName='default',WalkSpeed='0',RunSpeed='0',CanRun='0',WanderRange='0',WanderInterval='0',LiveTime='0',DisappearOnTimeout='0',Patrol='0',Follow='0',AlwaysRun='0')
    for k in ai_table['headers']:
        if k.startswith(('NormalSpell','InitSpell','DeadSpell','IdleSpell','CorpseSpell','EnterFightSpell','ChaseSpell','HelpFriendSpell','SignalIssuerSpell','SignalTargetSpell','InitAuraID','Param')):new_ai[k]='0'
    source_hashes={str(base/'setting/npc.txt'):npc_table['sha256'],str(base/'setting/new_ai.txt'):ai_table['sha256'],str(base/'setting/scene.txt'):scene_table['sha256'],str(args.audit):sha(args.audit.read_bytes())}
    cache={};terrain={};report=[];additions=[];created={};scene_records=collections.defaultdict(list);used_ids={};ai_needed=False
    client_by_tpl={p['template']:p['client'] for p in source['points'] if p.get('client')}
    def visible_name(value):return re.sub(r'\d+$','',value or '').strip()
    pairs={}
    for p in source['points']:
        if p['type']=='EActorClassType.EACT_NPC' and p['status']!='exists_on_map':pairs.setdefault((p['map'],p['template']),p)
    def reject(r,status,reason):r.update(status=status,reason=reason);report.append(r)
    for (mid,tpl),p in pairs.items():
        client=p.get('client')or{};native=npcs.get(str(tpl));r={k:p[k] for k in ('map','template','display','name','position','function')}
        if mid==147 and tpl in (7119,6476) or '鹏仔' in p['display']:
            reject(r,'preserved_user_hidden','User explicitly hid this Mongchon actor; never recreate it');continue
        if mid not in maps:reject(r,'missing_native_map','No native scene template exists; map migration required');continue
        m=maps[mid];name=m['ConfigName'];scn_path=base/'scene'/name/(name+'.scn')
        if mid not in cache:
            try:cache[mid]=(scn_path.read_bytes(),scn(scn_path))
            except (AssertionError,FileNotFoundError,struct.error) as e:cache[mid]=(None,str(e))
        raw,points=cache[mid]
        if raw is None:reject(r,'invalid_native_scene','Native SCN missing or not supported v12: '+str(points));continue
        source_hashes[str(scn_path)]=sha(raw)
        matches=[q for q in points if tpl in q['templates']]
        if any(q['auto'] for q in matches):reject(r,'already_present_now','Current runtime has this active template; baseline audit was older');continue
        if matches:
            r['inactive_point_ids']=[q['id'] for q in matches]
            reject(r,'preserved_inactive_or_conditional','Authored SCN already contains this template with autoSpawn=0; do not bypass scene/quest activation');continue
        aliases=[]
        for point in points:
            if not point['auto']:continue
            for existing in point['templates']:
                entry=npcs.get(str(existing),{});cn=client_by_tpl.get(existing,{})
                if entry.get('ActorType')=='4' and visible_name(p['display']) and visible_name(p['display']) in {visible_name(entry.get('DisplayName')),visible_name(cn.get('DisplayName'))}:
                    aliases.append(existing)
        if aliases:
            r['existing_alias_templates']=sorted(set(aliases))
            reject(r,'existing_function_alias','Same displayed NPC already active under an existing server template; preserve its business and avoid a duplicate');continue
        if client.get('HideHUDName','0') not in ('','0'):
            reject(r,'hidden_system_actor','Client HideHUDName is enabled; not a visible service NPC');continue
        if client.get('HideInExport','0') not in ('','0'):
            reject(r,'hidden_export_actor','Client HideInExport is enabled');continue
        if client.get('HideInVersion','0') not in ('','0'):
            reject(r,'version_gated','HideInVersion='+client['HideInVersion']+'; actual running version has not been verified');continue
        if m.get('Type')not in ('1','5') or int(m.get('InitLineCount') or 0)==0:
            reject(r,'dynamic_scene','Scene type '+m.get('Type','')+' / InitLineCount='+m.get('InitLineCount','')+' requires its own event/instance lifecycle');continue
        if not client:
            reject(r,'missing_client_template','Cannot display an actor absent from the supplied client table');continue
        if client.get('ActorType')!='4':
            reject(r,'non_service_actor_template','GMI NPC category disagrees with the actual client ActorType='+client.get('ActorType',''));continue
        if not native and client.get('BodyType')=='body0x0' and p['function']==0 and not client.get('DefaultDialogText'):
            reject(r,'conditional_scene_object','Client zero-body non-service object (door/trophy) has no native lifecycle; do not turn it into a permanent NPC');continue
        if not native and 'FlagTele' in client.get('Index',''):
            reject(r,'conditional_service_missing_native_logic','Flag battlefield teleport has no native template/war activation logic; an idle NPC would misrepresent the service');continue
        effective_ai={}
        if native:
            ai_id=int(native.get('AIData')or 0);row=ai_rows.get(ai_id)
            if row:effective_ai={k:row.get(k) or defaults.get(k,'') for k in ai_table['headers']}
            script=effective_ai.get('ScriptName','')
            script_file=base/'script/newai'/script/'main.lua'
            if row and script_file.is_file():
                uh=script_file.with_suffix('.uh');tree=uh.read_text(encoding='utf-8-sig',errors='replace') if uh.is_file() else ''
                if int(effective_ai.get('LiveTime')or 0)>0 or effective_ai.get('DisappearOnTimeout')=='1' or re.search(r'\bbatSuicide\b',tree):
                    reject(r,'dynamic_actor_lifecycle','Existing real AI '+str(ai_id)+' ('+script+') has expiry/suicide; do not make it permanent');continue
                chosen_ai=ai_id;r['ai_source']='existing native template AI'
            else:chosen_ai=common_ai;r['ai_source']='explicit stationary native AI; old template AI absent/unloadable'
        else:chosen_ai=common_ai;r['ai_source']='new native template with explicit stationary AI'
        phx=base/'scene'/name/(name+'.phx')
        try:
            if mid not in terrain:terrain[mid]=Terrain(phx)
            t=terrain[mid];source_hashes[str(phx)]=t.sha256
            ox,oy,oz=p['position'];x=int(131072+(ox-oy)*.7071)//128*128+64;y=int((ox+oy)*.7071)//128*128+64;z=t.ground(x,y)
            r.update(native_cm=[x,y,z],client_authored_cm=p['position'],height_difference_cm=round(z-oz,3),position_source='GMI old-world cm -> native O2N -> exact PHX grid center and ground')
            if abs(z-oz)>1024:raise ValueError('Authored GMI height differs from current native PHX by more than1024cm')
        except (ValueError,FileNotFoundError,struct.error) as e:
            reject(r,'terrain_mismatch',str(e));continue
        if mid not in used_ids:used_ids[mid]={q['id'] for q in points if q['kind']=='single'}
        ident=max(used_ids[mid],default=-1)+1
        if ident>=1024:reject(r,'single_point_capacity','Native single spawn IDs are limited to0..1023');continue
        used_ids[mid].add(ident)
        if not native:
            item=dict(native_donor)
            shared={'Index','BodyType','NameID','DisplayName','Level','GroupID','Quality','ShopID','ClientTemplateID','DefaultDialogText','IdentityName','IdentityIcon','NPCIcon','HUDDisplayIcon','ActorName','AvatarTemplate','FaceToActorWhenInteract'}
            shared.update(k for k in npc_table['headers'] if k.startswith('EnableDiag_'))
            for k in shared:
                if k in item and k in client and client[k]!='':item[k]=client[k]
            item.update(TemplateID=str(tpl),AIData=str(common_ai),AIDataID='0',ActorType='4',SpeciesType='2',Pattern='100',Invincible='1',NeverBeHit='1',ImmunePassiveMove='1',CanbeThrown='0',HideHUDName='0',Profit='0')
            created[str(tpl)]=item
            r['new_template']=True;r['business_scope']='client NPC identity and existing native generic menus only; new bespoke quest/activity scripts are not claimed implemented'
        else:r['new_template']=False;r['business_scope']='existing native NPC scripts/menus retained'
        ai_needed=ai_needed or chosen_ai==common_ai
        record=bytearray(148);struct.pack_into('<ii',record,0,tpl,ident);struct.pack_into('<iii',record,16,x*1024,y*1024,z*1024)
        struct.pack_into('<i',record,44,chosen_ai);struct.pack_into('<iiii',record,60,1,1,10000,10000)
        scene_records[mid].append(bytes(record));r.update(status='candidate_added',reason='Unconditional visible authored service NPC; no active or inactive template already on map',point_id=ident,native_ai=chosen_ai,facing='reconstructed0; GMI summary contains no rotation')
        additions.append(r);report.append(r)
    files=[]
    def write(rel,data):
        source=base/rel;target=out/'commonconfig'/rel;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(data)
        files.append({'relative':'commonconfig/'+rel.as_posix(),'source_path':str(source),'target':str(target),'before_sha256':sha(source.read_bytes()),'after_sha256':sha(data)})
    if created:
        raw=(base/'setting/npc.txt').read_bytes();new=append_records(raw,npc_table['headers'],list(created.values()),key='TemplateID');assert new.startswith(raw)
        check=table_bytes(new,npc_table['headers']);assert len(check)==len(npcs)+len(created)
        write(Path('setting/npc.txt'),new)
    if ai_needed:
        raw=(base/'setting/new_ai.txt').read_bytes();new=append_records(raw,ai_table['headers'],[new_ai],key='AIID');assert new.startswith(raw)
        write(Path('setting/new_ai.txt'),new)
    for mid,records in scene_records.items():
        name=maps[mid]['ConfigName'];raw,old=cache[mid];candidate=append_scn(raw,records);rel=Path('scene')/name/(name+'.scn');write(rel,candidate)
        parsed=scn(out/'commonconfig'/rel);assert len(parsed)==len(old)+len(records)
        def signature(point):return json.dumps({k:v for k,v in point.items() if k!='record_offset'},sort_keys=True)
        before_counts=collections.Counter(map(signature,old));after_counts=collections.Counter(map(signature,parsed))
        assert all(after_counts[k]>=v for k,v in before_counts.items())
    counts=dict(collections.Counter(r['status'] for r in report))
    manifest={'counts':counts,'missing_pairs_audited':len(report),'authored_npc_points_in_source':sum(p['type']=='EActorClassType.EACT_NPC' for p in source['points']),'other_actor_types_excluded':dict(collections.Counter(p['type'] for p in source['points'] if p['type']!='EActorClassType.EACT_NPC')),'new_templates':sorted(map(int,created)),'new_ai_id':common_ai if ai_needed else None,'files':files,'input_sha256':source_hashes,'entries':report,'deployed':False,'gui_verified':False,'old_records_and_other_blocks_unchanged':True,'runtime_modified':False,'remote_touched':False}
    (out/'MANIFEST.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf8')
    print(json.dumps({k:manifest[k] for k in ['counts','missing_pairs_audited','new_templates','new_ai_id','deployed']},ensure_ascii=True))

def table_bytes(raw,headers):
    from audit_settings import decode
    text,_=decode(raw);lines=[s for s in text.splitlines() if s.strip()]
    for line in lines:assert len(line.split('\t'))==len(headers),'Generated NPC column boundary'
    key=headers.index('TemplateID')
    return [s for s in lines[1:] if s.split('\t')[key].isdigit()]

if __name__=='__main__':main()

"""Read actual SCN v12 single AND weighted/group spawns; no deployment."""
from pathlib import Path
import argparse,csv,io,json,struct,sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'WsSettingsSync'))
import ws_settings_sync as crypto

def table(path):
    text,_=crypto.decode_text(path.read_bytes())
    return list(csv.DictReader(io.StringIO(text),delimiter='\t'))

def scn(path):
    b=path.read_bytes();_,version,count=struct.unpack_from('<IIi',b)
    assert version==12,(path,version)
    result=[];blocks={}
    for i in range(count):
        kind,size,at=struct.unpack_from('<iii',b,12+i*12);assert 0<=at<=at+size<=len(b)
        blocks[kind]=(at,size)
        if kind==1:
            n=struct.unpack_from('<i',b,at)[0];stride=(size-4)//n if n else 404
            if n:assert stride==148,(path,stride) # pack4:116 bytes +32-byte embedded script
            for j in range(n):
                off=at+4+j*stride;tpl,ident=struct.unpack_from('<ii',b,off)
                x,y,z=struct.unpack_from('<iii',b,off+16)
                result.append({'kind':'single','id':ident,'templates':[tpl],'x':x,'y':y,'z':z,
                    'ai':struct.unpack_from('<i',b,off+44)[0],'auto':struct.unpack_from('<i',b,off+60)[0],
                    'respawn':struct.unpack_from('<i',b,off+64)[0],'record_offset':off})
        if kind==2:
            pos=at+4;n=struct.unpack_from('<i',b,at)[0]
            for large in range(n):
                medium_count=struct.unpack_from('<i',b,pos+64)[0];pos+=68
                for medium in range(medium_count):
                    mid,auto,respawn,minimum,maximum,level=struct.unpack_from('<6i',b,pos)
                    small_count=struct.unpack_from('<i',b,pos+60)[0];pos+=64
                    for small in range(small_count):
                        weight,points,dynamic=struct.unpack_from('<3i',b,pos);pos+=12
                        for point in range(points):
                            x,y,z=struct.unpack_from('<iii',b,pos)
                            candidates=[struct.unpack_from('<ii',b,pos+80+k*8) for k in range(4)]
                            result.append({'kind':'group','id':[large,mid,small,point],
                                'templates':[tpl for tpl,w in candidates if tpl>0 and w>0],
                                'x':x,'y':y,'z':z,'ai':struct.unpack_from('<i',b,pos+28)[0],
                                'auto':auto,'respawn':respawn,'respawn_min':minimum,'respawn_max':maximum,
                                'record_offset':pos})
                            pos+=112
            assert pos==at+size,(path,pos,at+size)
    return result

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--root',type=Path,default=Path(r'D:\1.05\server-runtime-ws\bin\commonconfig'))
    parser.add_argument('--output',type=Path,required=True);parser.add_argument('--compact',action='store_true');args=parser.parse_args()
    root=args.root
    npcs={int(r['TemplateID']):r for r in table(root/'setting/npc.txt') if r.get('TemplateID','').isdigit()}
    scenes={int(r['SceneID']):r for r in table(root/'setting/scene.txt') if r.get('SceneID','').isdigit()}
    all_spawns={};summary=[];locations={};unsupported=[]
    for id,r in scenes.items():
        name=r['ConfigName'];path=root/'scene'/name/(name+'.scn')
        if not path.exists():continue
        version=struct.unpack_from('<I',path.read_bytes(),4)[0]
        if version!=12:
            unsupported.append({'map':id,'version':version,'name':r['MapName']});continue
        points=scn(path);all_spawns[id]=points
        for p in points:
            for npc in p['templates']:locations.setdefault(npc,[]).append({'map':id,**p})
        if id in (50,51,52,53,54,55,59,60,61,62,63,64,65,66,102,143,147,223,231,232,233,234,235,236,237,238,239,240,241,242,243,244,245):
            unique=sorted({npc for p in points for npc in p['templates']})
            summary.append({'map':id,'name':r['MapName'],'points':len(points),'group_points':sum(p['kind']=='group' for p in points),
                'templates':[{'id':npc,'name':npcs.get(npc,{}).get('DisplayName'),'quality':npcs.get(npc,{}).get('Quality'),
                    'actor':npcs.get(npc,{}).get('ActorType'),'ai':npcs.get(npc,{}).get('AIData')} for npc in unique]})
    quest_refs={}
    for q in table(root/'setting/quest.txt'):
        if not q.get('QuestTempID','').isdigit():continue
        for field in ('StartNPCNew','FinishNpcNew','FinishNPCNew','TalkNpcID'):
            raw=q.get(field,'')
            if raw.isdigit() and int(raw)>0:
                npc=int(raw);quest_refs.setdefault(npc,[]).append({'quest':int(q['QuestTempID']),'field':field,
                    'map':q.get('StartNPCMap' if field=='StartNPCNew' else 'TalkNpcMap' if field=='TalkNpcID' else '__unknown__','')})
    missing=[{'npc':id,'name':npcs.get(id,{}).get('DisplayName'),'references':refs} for id,refs in quest_refs.items() if id not in locations]
    interesting={id:{'name':r.get('DisplayName'),'ai':r.get('AIData'),'locations':locations.get(id,[])} for id,r in npcs.items()
        if id in (6114,6126,6528,7119,8611) or r.get('AIData')=='8611'}
    wrong_map=[{'npc':npc,'reference':ref} for npc,refs in quest_refs.items() for ref in refs
        if str(ref['map']).isdigit() and int(ref['map'])>0 and not any(p['map']==int(ref['map']) for p in locations.get(npc,[]))]
    report={'maps':summary,'services':interesting,'quest_npc_missing_static':missing,'quest_npc_missing_on_required_map':wrong_map,'locations':locations,'all_spawns':all_spawns,'unsupported_maps':unsupported}
    if args.compact:
        report.pop('all_spawns');report.pop('locations')
    args.output.write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({'maps_audited':len(all_spawns),'quest_npc_missing_static':len(missing),
        'selected_maps':[{'map':s['map'],'points':s['points'],'groups':s['group_points']} for s in summary]},ensure_ascii=False))
if __name__=='__main__':main()

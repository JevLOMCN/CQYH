"""Stage client quest 10000275 and its material/NPC dependencies, append-only."""
from pathlib import Path
import argparse, hashlib, json, math, re, struct, sys

from stage_quest_alignment import keyed, native_scalar_columns, staged_row
from audit_settings import table

REPO = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(REPO / 'Server/Tools/SwvenClientSync/NewFeatures/WorldNpcs'))
sys.path.insert(0, str(REPO / 'Server/Tools/TalentAudit'))
from stage_world_npcs import append_scn, append_records, scn, Terrain
from stage_map_sidecar_npcs import SpawnTerrain, parse_sidecar

def digest(data):
    return hashlib.sha256(data).hexdigest().upper()

def row_map(path, key, client=False):
    data=table(path,client)
    return data,{row[key]:row for values in data['rows'] if (row:=dict(zip(data['headers'],values)))[key].isdigit()}

def stage(common, exported, clients, output):
    if output.exists() and any(output.iterdir()):
        raise ValueError('Use a fresh candidate directory')
    output.mkdir(parents=True,exist_ok=True)
    files=[]
    def emit(relative,raw):
        path=output/relative;path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(raw)
        before=(common/relative).read_bytes()
        files.append(dict(relative=relative,sha256=digest(raw),before_sha256=digest(before)))
    qinfo, native = keyed(common/'setting/quest.txt',False,'QuestTempID')
    cinfo, client = keyed(clients/'quest.txt',True,'QuestTempID')
    _,green=keyed(clients/'quest_green.txt',True,'QuestTempID')
    q=client[10000275]
    assert q==green[10000275] and 10000275 not in native
    expect={'StartNPCNew':'6599','StartNPCMap':'147','FinishNpcNew':'6599','MinLevelLimit':'30',
            'MaxLevelLimit':'99','MaxCompleteCount':'1','ResetType':'0','StartType':'0','FinishType':'0',
            'CheckItem.CheckItemID1':'90410','CheckItem.CheckItemCnt1':'1','AwardExp':'100000',
            'AwardItem.AwardItemID1':'39501','AwardItem.AwardItemCnt1':'1','AwardItem.AwardItemBinded1':'1'}
    assert all(q[k]==v for k,v in expect.items())
    scalars=native_scalar_columns(REPO/'Server/Common/fusion/src/data/quest_data.cpp')
    projected=staged_row(q,None,qinfo['headers'],scalars)
    before=(common/'setting/quest.txt').read_bytes()
    # Native CTabFile is not a CSV parser; no quoting or embedded separators.
    assert all(not any(ch in value for ch in '\r\n\t"') for value in projected.values())
    raw=append_records(before,qinfo['headers'],[projected],key='QuestTempID')
    emit('setting/quest.txt',raw)
    result,rows=keyed(output/'setting/quest.txt',False,'QuestTempID')
    assert not result['badRows'] and len(rows)==len(native)+1 and rows[10000275]==projected
    for key,row in native.items():assert rows[key]==row
    metadata=(common/'setting/ws_quest_teleports.txt').read_bytes()
    metadata,n=re.subn(rb'(?m)(?<=^# ServerQuestSha256=)'+qinfo['sha256'].encode(),digest(raw).encode(),metadata)
    assert n==1
    emit('setting/ws_quest_teleports.txt',metadata)
    bindings=(common/'setting/ws_quest_reward_bindings.txt').read_bytes()
    assert b'10000275' not in bindings
    emit('setting/ws_quest_reward_bindings.txt',bindings+b'10000275\t0\t0\t39501\n')

    ninfo,native_npc=row_map(common/'setting/npc.txt','TemplateID')
    _,client_npc=row_map(exported/'config/npc.txt','TemplateID',True)
    assert '6599' not in native_npc
    ai,ais=row_map(common/'setting/new_ai.txt','AIID')
    assert ais['9700']['ScriptName']=='default'
    assert all(ais['9700'][k] in ('','0') for k in ('WalkSpeed','RunSpeed','WanderRange','LiveTime','DisappearOnTimeout'))
    npc=dict(native_npc['6155']);auth=client_npc['6599']
    shared={'Index','BodyType','NameID','DisplayName','Level','GroupID','Quality','ShopID','ClientTemplateID',
            'DefaultDialogText','IdentityName','IdentityIcon','NPCIcon','HUDDisplayIcon','ActorName','AvatarTemplate','FaceToActorWhenInteract'}
    shared.update(k for k in ninfo['headers'] if k.startswith('EnableDiag_'))
    for key in shared:
        if key in npc and key in auth:npc[key]=auth[key]
    npc.update(TemplateID='6599',AIData='9700',AIDataID='0',ActorType='4',SpeciesType='2',Pattern='100',
               Invincible='1',NeverBeHit='1',ImmunePassiveMove='1',CanbeThrown='0',HideHUDName='0',Profit='0')
    emit('setting/npc.txt',append_records((common/'setting/npc.txt').read_bytes(),ninfo['headers'],[npc],key='TemplateID'))

    mapkey='MirPb01'
    sidecar=exported/f'native-world/MapsGlobalInfo/{mapkey}.navipoints'
    point=next(node for node in parse_sidecar(sidecar) if node.attrib.get('Name')=='Qst_10000275')
    ox,oy,oz=map(float,re.findall(r'[XYZ]=(-?\d+(?:\.\d+)?)',point.attrib['Position']))
    target=(131072+(ox-oy)*math.sqrt(.5),(ox+oy)*math.sqrt(.5))
    source=common/f'scene/{mapkey}/{mapkey}.scn'
    points=scn(source);assert not any(6599 in p['templates'] for p in points)
    existing={(p['x']//131072,p['y']//131072) for p in points if p['auto']}
    terrains=[SpawnTerrain(path) for path in (source.with_suffix('.phx'),exported/f'native-world/scene/{mapkey}/{mapkey}.phx')]
    choices=[]
    for dx in range(-3,4):
        for dy in range(-3,4):
            x=int(target[0])//128*128+64+dx*128;y=int(target[1])//128*128+64+dy*128
            if (x//128,y//128) in existing:continue
            try:
                z=[t.floor(x,y,oz+128) for t in terrains]
                # Also check movement flags, not just a height projection.
                for terrain in terrains:Terrain.ground(terrain,x,y)
            except ValueError:continue
            if z[0]!=z[1] or abs(z[0]-oz)>256:continue
            choices.append((math.dist(target,(x,y)),x,y,z[0]))
    assert choices,'No shared walkable floor near the authored quest objective'
    _,x,y,z=min(choices)
    spawnid=max(p['id'] for p in points if p['kind']=='single')+1;assert spawnid<1024
    record=bytearray(148);struct.pack_into('<ii',record,0,6599,spawnid)
    struct.pack_into('<iii',record,16,x*1024,y*1024,z*1024)
    struct.pack_into('<i',record,44,9700);struct.pack_into('<iiii',record,60,1,1,10000,10000)
    emit(f'scene/{mapkey}/{mapkey}.scn',append_scn(source.read_bytes(),[bytes(record)]))

    sinfo=table(common/'setting/shop.txt')
    shop=[dict(zip(sinfo['headers'],r)) for r in sinfo['rows']]
    assert not any(r['ItemID']=='90410' for r in shop)
    grocery=[r for r in shop if r['ShopID']=='15'];assert grocery
    _,item_rows=row_map(common/'setting/item.txt','ID')
    # Client specifies the seller but not its offer price. Reuse the current
    # material template's base price, explicitly recorded for later tuning.
    price=int(item_rows['90410']['Price']);assert price>0
    offer=dict(grocery[0]);offer.update(Index=str(max(int(r['Index']) for r in grocery)+1),ItemID='90410',
        ItemName=item_rows['90410']['Name'],ItemCount='1',CostItemID1='MONEYTYPE_02',CostValue1=str(price),CostItemID2='',CostValue2='')
    emit('setting/shop.txt',append_records((common/'setting/shop.txt').read_bytes(),sinfo['headers'],[offer]))
    report=dict(quest=10000275,name=q['QuestName'],client_sha256=cinfo['sha256'],conditions=expect,files=files,
        npc=dict(template=6599,scene=147,point=spawnid,native_cm=[x,y,z],position_policy='reconstructed nearest shared walkable cell to authored Qst_10000275; no authored NPC point exists',authored_objective_cm=[ox,oy,oz]),
        material_offer=dict(shop=15,index=int(offer['Index']),item=90410,count=1,gold=price,price_policy='current native item base Price, not a claimed recovered original shop price'),
        saved_completion_variable=1956,gui_verified=False,deployed=False)
    (output/'manifest.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n','utf-8')
    print(json.dumps(report,ensure_ascii=False))

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    for key in ('common','exported','clients','output'):parser.add_argument('--'+key,required=True,type=Path)
    args=parser.parse_args();stage(args.common,args.exported,args.clients,args.output)

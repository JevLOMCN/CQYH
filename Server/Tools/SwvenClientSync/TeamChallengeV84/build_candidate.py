from pathlib import Path
import sys,hashlib,json,re,csv,io
BASE=Path(__file__).resolve().parent
REPO=Path('D:/1.05/1.05CQYH/CQYH')
RUNTIME=Path('D:/1.05/releases/ws-release-20261201-v2/runtime/bin/commonconfig')
CLIENT=Path('D:/1.05/compat-audit-20261213/map-npc/client-export/config')
for name in ['TalentAudit','WsSettingsSync','WorldServiceFix','SwvenSettingsSync','SwvenClientSync/NewFeatures/WorldNpcs']:
 sys.path.insert(0,str(REPO/'Server/Tools'/name))
from append_records import append_records
from audit_world_services import scn
from stage_world_npcs import Terrain
from audit_settings import table
def sha(b):return hashlib.sha256(b).hexdigest().upper()
def text(p):
 b=p.read_bytes()
 if b.startswith((b'\xff\xfe',b'\xfe\xff')):return b.decode('utf-16')
 for enc in ['utf-8-sig','gb18030']:
  try:return b.decode(enc)
  except UnicodeError:pass
 raise ValueError(p)
def rows(p):return list(csv.DictReader(io.StringIO(text(p)),delimiter='\t'))
occupied=[]
for p in CLIENT.glob('*.txt'):
 for no,line in enumerate(text(p).splitlines(),1):
  if re.search(r'\bvtRole\t(?:2046|2047)\t',line):occupied.append([str(p),no,'client role variable'])
for root in [REPO/'Server/NewServer/src/gameworld',REPO/'Server/NewServer/inc/gameworld',REPO/'Server/Common/define',RUNTIME/'script']:
 for p in root.rglob('*'):
  if p.suffix.lower() not in ['.h','.cpp','.lua','.lh']:continue
  t=text(p)
  if re.search(r'(?:GetVariable|SetVariable|AddVariable)\s*\(\s*(?:2046|2047)\b',t):occupied.append([str(p),'role variable API'])
assert not occupied,occupied
spawns=scn(RUNTIME/'scene/MirAct10/MirAct10.scn')
target=[s for s in spawns if s['kind']=='group' and s['id'][1]==1]
assert len(target)==11 and all(s['auto']==1 and s['respawn']==0 for s in target)
assert all(1410<=n<1420 for s in target for n in s['templates'])
phx=RUNTIME/'scene/MirAct10/MirAct10.phx'; terrain=Terrain(phx)
assert terrain.ground(113536,36352)==8192
npctable=table(RUNTIME/'setting/npc.txt')
npcs={int(r[npctable['headers'].index('TemplateID')]) for r in npctable['rows'] if r[npctable['headers'].index('TemplateID')].isdigit()}
assert all(n in npcs for s in target for n in s['templates'])
itemrows=rows(CLIENT/'item_green.txt')
profiles={int(r['ID']):r for r in itemrows if r['ID'].isdigit() and int(r['ID']) in [2377,2411,2421,2431]}
assert set(profiles)=={2377,2411,2421,2431}
source=RUNTIME/'setting/dungeon.txt'; raw=source.read_bytes(); t=table(source)
assert all(r[0]!='73' for r in t['rows'])
header=t['headers']; data={key:'0' for key in header}
data.update(SceneID='73',InitState='1',MinLevel='20',MaxLevel='55',RoleLimit='20',MaxEnterCount='99',StandardTime='-1')
for key in ['StandardBossValue','StandardEliteNpcValue','StandardSwiftTime']:data[key]='-1'
for n in range(1,5):data['CustomGoalVarID'+str(n)]='-1';data['CustomGoalVarValue'+str(n)]='-1'
candidate=append_records(raw,header,[data],key='SceneID')
out=BASE/'payload/bin/commonconfig/setting/dungeon.txt';out.parent.mkdir(parents=True,exist_ok=True);out.write_bytes(candidate)
assert candidate[:len(raw)]==raw
report={
 'status':'isolated first activity implementation, not four-activity completion',
 'npc':4808,'map':73,'medium':1,'targetCount':11,'spawnSourceSHA256':sha((RUNTIME/'scene/MirAct10/MirAct10.scn').read_bytes()),
 'entry':{'x':113536,'y':36352,'z':8192,'unit':'native cm','floorValidated':True,'phxSHA256':sha(phx.read_bytes())},
 'roleVariableReservation':{'day':2046,'score':2047,'explicitCollisionMatches':occupied,'arraySize':2048},
 'originalContentUnmodified':['all SCN','all NPC combat values','other activities','quest table','live runtime'],
 'rewardProfiles':profiles,
 'dungeon':{'source':str(source),'stockSHA256':sha(raw),'candidate':str(out),'newSHA256':sha(candidate),'oldBytesIdentical':True,'added':data},
 'remaining':{'80':'public map; no private team host or clear/reward producer','76':'294 authored conditional monsters, automatic keeper6211 has no script','36':'no authored monsters or guardian event; no host'},
 'protocol':{'newInteraction':118,'canonicalInteraction':117,'newOption':120,'canonicalOption':119,'optionBytes':6,'downDialog':'167 to169'},
 'ruleBoundary':'668001 trial is unrelated; no privilege/10000-gold/6-person trial rule is reused',
 'checks':['native production object compiled','actual source included in host mock test','true stock SCN/PHX fixture checks','append-only dungeon candidate']}
(BASE/'AUDIT_AND_CANDIDATE.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
(BASE/'dungeon73-row.json').write_text(json.dumps(data,indent=2),encoding='utf-8')
manifest=[]
for root in [BASE/'source',BASE/'objects',BASE/'payload']:
 for p in root.rglob('*'):
  if p.is_file() and p.suffix.lower() in ['.cpp','.h','.obj','.txt']:manifest.append({'file':str(p),'sha256':sha(p.read_bytes()),'size':p.stat().st_size})
(BASE/'CANDIDATE_MANIFEST.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8')
print(json.dumps({'completed':True,'fixtureTargets':len(target),'dungeonOldBytesIdentical':True,'manifestFiles':len(manifest)}))


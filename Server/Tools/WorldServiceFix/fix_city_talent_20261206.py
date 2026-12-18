"""Stage byte-preserving local city gates and stationary talent-NPC repair."""
from pathlib import Path
import re,json,hashlib,shutil,datetime
REPO=Path(__file__).resolve().parents[2]
RUNTIME=Path('D:/1.05/releases/ws-release-20261201-v2/runtime')
AUDIT=Path('D:/1.05/compat-audit-20261206/city-talent')
FILES=('script/newai/6528/main.uh','script/stringtable/stringtable.lh','setting/scene.txt','setting/npc.txt')
def sha(b):return hashlib.sha256(b).hexdigest()
def row_patch(raw,key,changes):
    if raw.startswith(b'\xff\xfe'):
        return row_patch(raw.decode('utf-16').encode('utf-8'),key,changes).decode('utf-8').encode('utf-16')
    lines=raw.splitlines(keepends=True);head=lines[0].removeprefix(b'\xef\xbb\xbf').rstrip(b'\r\n').split(b'\t');ki=head.index(key.encode())
    seen=set()
    for i,line in enumerate(lines[1:],1):
        cells=line.rstrip(b'\r\n').split(b'\t')
        if len(cells)<=ki or cells[ki].decode('ascii',errors='ignore') not in changes:continue
        ident=cells[ki].decode();assert ident not in seen;seen.add(ident)
        assert len(cells)==len(head),(key,ident,len(cells),len(head))
        for field,value in changes[ident].items():cells[head.index(field.encode())]=str(value).encode('ascii')
        ending=line[len(line.rstrip(b'\r\n')):];lines[i]=b'\t'.join(cells)+ending
    assert seen==set(changes),(key,seen)
    return b''.join(lines)
def transform(rel,raw):
    if rel.endswith('6528/main.uh'):
        for option,level in [(24,40),(25,46),(26,44)]:
            pattern=rb'(batRoleCheckInteractOption,param=\{'+str(option).encode()+rb'\}.*?batRoleCheckLevel,param=\{boGTE,)\d+'
            raw,n=re.subn(pattern,lambda m:m[1]+str(level).encode(),raw,flags=re.S)
            assert n==1,(option,n)
        return raw
    if rel.endswith('stringtable.lh'):
        pattern=rb'(enum\s*=\s*"strWorldCities"[^\r\n]*)'
        def menu(m):
            line=m[0]
            for city,level in [('白日门',40),('苍月岛',46),('魔龙城',44)]:
                line,n=re.subn(city.encode()+r'（\d+级）'.encode(),(city+f'（{level}级）').encode(),line)
                assert n==1,(city,n)
            return line
        out,n=re.subn(pattern,menu,raw);assert n==1;return out
    if rel.endswith('scene.txt'):
        return row_patch(raw,'SceneID',{str(scene):{'MinPlayerLevel':level,'MinPortalLevel':level} for scene,level in [(102,40),(50,46),(231,44)]})
    if rel.endswith('npc.txt'):
        return row_patch(raw,'TemplateID',{'6493':{'Pattern':100,'SpeciesType':2,'Invincible':1,'NeverBeHit':1,'ImmunePassiveMove':1,'CanbeThrown':0}})
    raise ValueError(rel)
def main():
    AUDIT.mkdir(parents=True,exist_ok=True);records=[]
    roots={'runtime':RUNTIME/'bin/commonconfig','repository':REPO/'NewServer/bin/commonconfig'}
    # Stage every file before changing either local copy.
    for label,root in roots.items():
        for rel in FILES:
            source=root/rel;before=source.read_bytes();after=transform(rel,before)
            target=AUDIT/'candidate'/label/rel;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(after)
            records.append({'label':label,'relative':rel,'target':str(source),'before':sha(before),'after':sha(after)})
    # Confirm the existing dedicated AI has no lifetime or offensive/move hooks.
    for label,root in roots.items():
        raw=(root/'setting/new_ai.txt').read_bytes()
        if raw.startswith(b'\xff\xfe'):raw=raw.decode('utf-16').encode('utf-8')
        lines=raw.splitlines();h=lines[0].removeprefix(b'\xef\xbb\xbf').split(b'\t')
        rows=[dict(zip(h,line.split(b'\t'))) for line in lines[1:]]
        ai=next(v for v in rows if v.get(b'AIID')==b'6493')
        assert ai[b'LiveTime']==b'0' and ai[b'ScriptName']==b'default'
        for k in (b'CanWalk',b'CanRun',b'WanderRange',b'ScanEnemyRange'):
            if k in ai:assert ai[k]==b'0',(label,k,ai[k])
    backup=AUDIT/('backup-'+datetime.datetime.now().strftime('%Y%m%d-%H%M%S'))
    for entry in records:
        dest=Path(entry['target']);assert sha(dest.read_bytes())==entry['before']
        b=backup/entry['label']/entry['relative'];b.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(dest,b)
    for entry in records:
        source=AUDIT/'candidate'/entry['label']/entry['relative'];shutil.copy2(source,entry['target']);assert sha(Path(entry['target']).read_bytes())==entry['after']
    report={'branch':'codex/ws-sync-105','remote_touched':False,'services_started':False,'gui_verified':False,'ws_verified':False,'city_levels':{'102':40,'50':46,'231':44},'talent_npc':{'id':6493,'pattern':100,'pattern_hp':9999,'invincible':True,'live_time':0},'backup':str(backup),'files':records}
    (AUDIT/'deployment.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    print('4 local runtime files and 4 repository files patched; services left stopped')
if __name__=='__main__':main()

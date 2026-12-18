"""Stage boss schedules/tree balance from each current baseline; never deploy.

Existing authored daily bosses retain their times. Former hourly SCN leaders
use hourly wall-clock slots; no alive boss is removed to make room for a slot.
"""
from pathlib import Path
import argparse
import hashlib
import json
import re
import struct
from audit_world_services import scn

def sha(b):return hashlib.sha256(b).hexdigest()

def decode(b):
    if b.startswith((b'\xff\xfe',b'\xfe\xff')):return b.decode('utf-16'),'utf-16'
    if b.startswith(b'\xef\xbb\xbf'):return b.decode('utf-8-sig'),'utf-8-sig'
    try:return b.decode('utf8'),'utf8'
    except UnicodeDecodeError:return b.decode('gb18030'),'gb18030'

def patch_table(b,id_column,target,source,fields=None,metadata=None):
    text,enc=decode(b);lines=text.splitlines(keepends=True);h=lines[0].rstrip('\r\n').split('\t');col=h.index(id_column)
    records={}
    for i,l in enumerate(lines[1:],1):
        cells=l.rstrip('\r\n').split('\t')
        if len(cells)==len(h) and cells[col].isdigit():
            if int(cells[col]) in records:raise ValueError('Duplicate table identity')
            records[int(cells[col])]=(i,cells)
    src=records[source][1];existing=records.get(target)
    out=list(existing[1] if existing else src)
    for k in fields if fields is not None else h:out[h.index(k)]=src[h.index(k)]
    out[col]=str(target)
    for k,v in (metadata or {}).items():out[h.index(k)]=v
    if existing:
        i,old=existing;ending=lines[i][len(lines[i].rstrip('\r\n')):];lines[i]='\t'.join(out)+ending
    else:
        ending='\r\n' if '\r\n' in text else '\n'
        if lines and not lines[-1].endswith(('\r','\n')):lines[-1]+=ending
        lines.append('\t'.join(out)+ending)
    return ''.join(lines).encode(enc),dict(fields=fields or 'all drop columns',source=source,target=target,added=not bool(existing))

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    for k in ('root','out','points'):ap.add_argument('--'+k,type=Path,required=True)
    a=ap.parse_args();a.out.mkdir(parents=True,exist_ok=True);changes=[]
    def output(rel,b,reason):
        old=(a.root/rel).read_bytes();p=a.out/rel;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(b)
        changes.append(dict(path=str(rel),before=sha(old),after=sha(b),reason=reason))
    # These are logical combat choices; appearance/template ID/body footprint
    # remain the actual tree. Pattern911 supplies HP/attack/defence together.
    fields=['Level','Pattern','AIData','AttackRange','ForceID','RivalForceID','Affix','Broadcast']
    rel=Path('setting/npc.txt');b,detail=patch_table((a.root/rel).read_bytes(),'TemplateID',5148,5306,fields)
    output(rel,b,dict(tree_balance=detail))
    rel=Path('setting/drop_npc_id.txt');b,detail=patch_table((a.root/rel).read_bytes(),'NpcTemplateID',5148,5306,
        metadata={'npcname':'Magic Dragon Tree Boss','npcmap':'Magic Dragon City'})
    output(rel,b,dict(tree_drop=detail))
    text,_=decode((a.root/'setting/scene.txt').read_bytes());ls=text.splitlines();h=ls[0].split('\t')
    scenes={int(r[0]):dict(zip(h,r)) for l in ls[1:] if (r:=l.split('\t'))[0].isdigit()}
    # Remove the old automatic paths for the SAME scheduled leader only.
    # Keep every SCN block, other NPC, point identity and coordinate intact.
    targets=[(5148,231),(5283,244),(5273,55),(5657,66)]
    native_points=[]
    for tpl,scene in targets:
        name=scenes[scene]['ConfigName'];rel=Path('scene')/name/(name+'.scn');old=(a.root/rel).read_bytes();b=bytearray(old)
        matches=[p for p in scn(a.root/rel) if p['kind']=='single' and tpl in p['templates']]
        if len(matches)>1:raise ValueError('Ambiguous canonical boss point')
        for p in matches:
            off=p['record_offset'];struct.pack_into('<ii',b,off+60,0,0)
            native_points.append(dict(template=tpl,scene=scene,native_cm=[p[k]/1024 for k in ('x','y','z')],
                range_cm=struct.unpack_from('<H',old,off+28)[0],position_basis='existing authored native boss point'))
        if bytes(b)!=old:output(rel,bytes(b),dict(disabled_auto_only=tpl,scene=scene))
    points={p['template']:p for p in json.loads(a.points.read_text(encoding='utf8'))}
    for p in native_points:
        x,y,z=p['native_cm'];p['o_cm']=[round((x-131072+y)/1.4142),round((y-x+131072)/1.4142),round(z)]
        points[p['template']]=p
    schedules=[(5273,55,'00:05:00',3600),(5657,66,'00:15:00',3600),(5283,244,'00:25:00',3600),
               (5751,124,'20:10:00',86400),(2708,123,'20:20:00',86400),(2520,110,'20:30:00',86400),
               (5148,231,'20:40:00',86400)]
    rel=Path('script/activity/spawn_npc.lua');b=(a.root/rel).read_bytes();text,enc=decode(b)
    if 'WS_BOSS_LIFECYCLE_20261207' in text:raise ValueError('Schedule already staged')
    at=text.rfind('};');assert at>=0;newline='\r\n' if '\r\n' in text else '\n';lines=['','-- WS_BOSS_LIFECYCLE_20261207: slots; live leader skips; no lifespan.']
    for tpl,scene,time,interval in schedules:
        p=points[tpl];assert p['scene']==scene
        x,y,z=p['o_cm'];radius=p.get('range_cm',0) if tpl not in (5148,5283) else 0
        lines += [f"{{ closed = false, npc = {{ {tpl} }}, count = 1, time = '2026-12-07 {time} {interval} 36500', pos = {{",
                  f'    {{ scene = {scene}, x = {x}, y = {y}, z = {z}, range = {radius} }},', '}},']
    text=text[:at]+newline.join(lines)+newline+text[at:]
    output(rel,text.encode(enc),dict(schedules=schedules,positions=list(points.values())))
    (a.out/'manifest.json').write_text(json.dumps(changes,ensure_ascii=False,indent=2),encoding='utf8')
    print(json.dumps(dict(files=len(changes),schedules=schedules),ensure_ascii=False))

if __name__=='__main__':main()

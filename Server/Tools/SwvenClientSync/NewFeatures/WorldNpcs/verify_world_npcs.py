"""Independently verify a staged manifest, input SHA and byte-preserved blocks."""
from pathlib import Path
import argparse,collections,hashlib,json,random,struct,sys
from stage_world_npcs import append_scn,sha,table,Terrain

def blocks(raw):
    version,count=struct.unpack_from('<Ii',raw,4);assert version==12
    return [(kind,raw[at:at+size]) for kind,size,at in
        (struct.unpack_from('<iii',raw,12+12*i) for i in range(count))]

def main():
    parser=argparse.ArgumentParser();parser.add_argument('candidate',type=Path);args=parser.parse_args()
    m=json.loads((args.candidate/'MANIFEST.json').read_text(encoding='utf8'));checks=0
    def check(value):
        nonlocal checks
        checks+=1
        if not value:raise AssertionError('Candidate check '+str(checks)+' failed')
    check(m['missing_pairs_audited']==len(m['entries'])==103)
    added=[e for e in m['entries'] if e['status']=='candidate_added'];check(len(added)==31)
    check(not any(e['map']==147 and e['template']in(7119,6476) for e in added))
    check(not any(e['template']in(6099,6535,6923) for e in added))
    for path,expected in m['input_sha256'].items():check(sha(Path(path).read_bytes())==expected)
    for f in m['files']:
        original=Path(f['source_path']).read_bytes();current=Path(f['target']).read_bytes()
        check(sha(original)==f['before_sha256']);check(sha(current)==f['after_sha256'])
        if f['relative'].endswith('.scn'):
            before=blocks(original);after=blocks(current);check(len(before)==len(after))
            for (kind,data),(new_kind,new_data) in zip(before,after):
                check(kind==new_kind)
                if kind!=1:check(data==new_data)
                else:
                    count=struct.unpack_from('<i',data)[0];new_count=struct.unpack_from('<i',new_data)[0]
                    check(new_count>count);check(new_data[4:4+148*count]==data[4:])
                    tail=new_data[4+148*count:];check(len(tail)==(new_count-count)*148)
                    ids={struct.unpack_from('<i',new_data,4+i*148+4)[0] for i in range(new_count)}
                    check(len(ids)==new_count and all(0<=i<1024 for i in ids))
                    for offset in range(0,len(tail),148):
                        tpl,ident=struct.unpack_from('<ii',tail,offset)
                        check(any(e['template']==tpl and e['point_id']==ident for e in added))
                        check(struct.unpack_from('<iiii',tail,offset+60)==(1,1,10000,10000))
        else:
            check(current.startswith(original));t=table(Path(f['target']))
            check(not t['badRows'])
    npc=table(args.candidate/'commonconfig/setting/npc.txt');nmap={r[npc['headers'].index('TemplateID')]:dict(zip(npc['headers'],r))for r in npc['rows']}
    ai=table(args.candidate/'commonconfig/setting/new_ai.txt');amap={r[ai['headers'].index('AIID')]:dict(zip(ai['headers'],r))for r in ai['rows']}
    new_ai=amap[str(m['new_ai_id'])];check(new_ai['ScriptName']=='default')
    for key,value in new_ai.items():
        if key in ('AIDescription','Head','ScriptName')or not value:continue
        check(value not in ('Server','Client','Both'));int(value)
    for field in ('LiveTime','DisappearOnTimeout','WanderRange','CanRun','Patrol','Follow'):check(new_ai[field]=='0')
    for tpl in m['new_templates']:
        r=nmap[str(tpl)];check(r['AIData']==str(m['new_ai_id']) and r['Pattern']=='100')
        check(r['ActorType']=='4' and r['Invincible']=='1' and r['NeverBeHit']=='1')
        check(r['ClientTemplateID']==str(tpl))
    # Exercise the actual append primitive with empty/nonempty spawn blocks,
    # opaque other blocks and unknown trailing bytes; no full serialization.
    rng=random.Random(1301)
    for n in (0,1,3,12):
        for count in (1,2,7):
            bodies=[(1,struct.pack('<i',n)+rng.randbytes(n*148)),(2,rng.randbytes(37)),(99,rng.randbytes(12))]
            at=48;descriptors=[]
            for kind,data in bodies:descriptors.append(struct.pack('<iii',kind,len(data),at));at+=len(data)
            raw=struct.pack('<IIi',0x1234,12,3)+b''.join(descriptors)+b''.join(v for _,v in bodies)+b'unknown-trailer'
            records=[rng.randbytes(148) for _ in range(count)];out=append_scn(raw,records)
            check(out.endswith(b'unknown-trailer'));check(len(out)==len(raw)+count*148)
            for i,(kind,data) in enumerate(blocks(out)):
                check(kind==bodies[i][0])
                if kind!=1:check(data==bodies[i][1])
                else:check(data[4:4+n*148]==bodies[0][1][4:] and data[4+n*148:]==b''.join(records))
    result={'checks':checks,'passed':True,'candidate_points':len(added),'new_templates':len(m['new_templates']),'changed_files':len(m['files']),'gui_verified':False,'live_spawn_verified':False,'runtime_modified':False,'remote_touched':False}
    (args.candidate/'VERIFICATION.json').write_text(json.dumps(result,indent=2),encoding='utf8');print(json.dumps(result))

if __name__=='__main__':main()

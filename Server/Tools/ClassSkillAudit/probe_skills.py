"""Sequential skill diagnostics on owned roles and exact spawned NPC fixtures."""
from pathlib import Path
import argparse,collections,json,secrets,struct,sys,time,traceback
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'WorldServiceFix'))
from probe_services import Client,gm as _gm,inventory

def gm(c,command):
    at=len(c.received);_gm(c,command)
    parts=command.split()
    if parts and parts[0].lower()=='equiprune':
        expected=(int(parts[1]),int(parts[-1]))
        def acknowledged():return any(k==101 and len(p)==6 and (struct.unpack_from('<H',p,2)[0],p[4])==expected for k,p in c.received[at:])
        if not acknowledged():c.drain(1)
        assert acknowledged(),f'GM rune fixture rejected or no WS101 acknowledgement: {command}'
def spawn_owned_npc(c,template):
    before=set(c.npcs);gm(c,f'summonnpc {template}')
    fresh=lambda:[o for o,n in c.npcs.items() if o not in before and n.get('template')==template]
    if not fresh():c.wait(65,seconds=3,predicate=lambda p:struct.unpack_from('<I',p,2)[0] not in before and struct.unpack_from('<H',p,6)[0]==template)
    found=fresh();assert len(found)==1,('Owned NPC spawn/metadata missing',template,found)
    return found[0]
def wait_for_private_players(actors,seconds=30):
    """Wait out genuine visibility/logout messages; never ignore a foreign role."""
    owned={a.role for a in actors};start=time.monotonic()
    while True:
        foreign={o for a in actors for o in a.actors if o>>28==0}-owned
        if not foreign:return round(time.monotonic()-start,3)
        assert time.monotonic()-start<seconds, f'Foreign visible roles remain: {sorted(foreign)}'
        for a in actors:a.drain(.5)
class Tracked(Client):
    def wait(self,wanted,seconds=8,predicate=lambda p:True):
        # NameServer/DB creation took13s during a real local build. Keep all
        # combat deadlines unchanged; only allow a bounded creation handshake.
        return super().wait(wanted,30 if wanted==1005 and seconds==8 else seconds,predicate)
    def __init__(self,job):
        self.actors={};self.dead=set()
        try:super().__init__('ca',class_id=job)
        except Exception as exc:
            # Only creation/result error packets, never account tickets or
            # credentials, are retained when construction fails.
            detail=[{'id':k,'hex':p.hex()} for k,p in self.received if k in (108,1003,1004,1005)]
            raise RuntimeError(f'{exc}; creation_results={detail}; errors={self.errors}') from exc
    def track(self,k,p):
        if k==41:
            # A real scene load invalidates the old visibility set. Keeping
            # owned/foreign actors from another map falsely blocks fixtures.
            self.actors.clear();self.npcs.clear()
        super().track(k,p)
        if k==60:self.actors[struct.unpack_from('<I',p,3)[0]]=struct.unpack_from('<HH',p,8)
        elif k==44:
            oid=struct.unpack_from('<I',p,2)[0];self.actors[oid]=struct.unpack_from('<HH',p,6)
            if oid==self.role:self.position=self.actors[oid]
        elif k==66:
            # Summoned actors use their owner-bearing metadata packet, not65.
            oid=struct.unpack_from('<I',p,2)[0]
            self.npcs.setdefault(oid,{})['template']=struct.unpack_from('<H',p,6)[0]
        elif k in (46,47):self.actors[struct.unpack_from('<I',p,2)[0]]=struct.unpack_from('<HH',p,8)
        elif k in (48,49):
            oid=struct.unpack_from('<I',p,2)[0];self.actors[oid]=struct.unpack_from('<HH',p,7)
            if oid==self.role:self.position=self.actors[oid]
        elif k==55:self.dead.add(struct.unpack_from('<I',p,2)[0])
        elif k==62:self.actors.pop(struct.unpack_from('<I',p,2)[0],None)
        elif k==63:
            for a in range(4,len(p),4):self.actors.pop(struct.unpack_from('<I',p,a)[0],None)
def main():
    parser=argparse.ArgumentParser();parser.add_argument('output',type=Path);parser.add_argument('--class-id',type=int,required=True)
    parser.add_argument('--spells',required=True);parser.add_argument('--distance-grids',type=int,default=0)
    parser.add_argument('--learn-fixture',action='store_true');parser.add_argument('--rune',type=int,default=0);parser.add_argument('--switch-spells',default='');args=parser.parse_args()
    switch_spells={int(x) for x in args.switch_spells.split(',') if x}
    report={'completed':False,'gui_verified':False,'owned_disposable_role_only':True,'class':args.class_id,'skills':[]};c=None;fixtures=set()
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(args.class_id);report['role']=c.role;gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp')
        starters={0:99900002,1:99900003,2:89900002,3:99900070,4:99900003,5:99900100}
        weapon=next((i for i in inventory(c.received) if i['template']==starters[args.class_id]),None)
        if weapon:
            c.game.send(struct.pack('<HBBBB',44,weapon['container'],weapon['slot'],0,0));assert c.wait(129);c.drain(.3)
        else:report['missing_starter_weapon']=starters[args.class_id]
        report['attributes']={p[2]:struct.unpack_from('<i',p,3)[0] for k,p in c.received if k==77}
        gm(c,'jump sncs1');assert c.wait(41) or any(k==41 for k,p in c.received[-10:])
        c.game.send(struct.pack('<HH',642,0));assert c.wait(39);assert c.scene==174;c.drain(.5)
        for serial,spell in enumerate(map(int,args.spells.split(',')),1):
            if args.learn_fixture:gm(c,f'learnspell {spell} 0')
            if args.rune:gm(c,f'equiprune {spell} {args.rune}')
            assert not [oid for oid in c.actors if oid>>28==0 and oid!=c.role],'Foreign player in test area'
            before=set(c.npcs);gm(c,'summonnpc 5218');c.drain(.4)
            fresh=[oid for oid,n in c.npcs.items() if oid not in before and n.get('template')==5218];assert len(fresh)==1
            target=fresh[0];fixtures.add(target);pos=c.actors[target]
            if args.distance_grids:
                nx,ny=c.position[0]*4+args.distance_grids*128,c.position[1]*4
                ox=round((nx-131072+ny)/1.4142);oy=round((ny-nx+131072)/1.4142)
                gm(c,f'jump 174 0 {ox} {oy}');c.drain(.5)
                pos=c.actors.get(target,pos)
            gm(c,'fullhp');gm(c,'fullmp');mark=len(c.received);error=len(c.errors);start=c.position
            c.game.send(struct.pack('<HH',33,spell) if spell in switch_spells else struct.pack('<HHBBIHHH',34,spell,serial&255,1,target,*pos,0));c.drain(3)
            events=c.received[mark:];hits=[]
            for k,p in events:
                if k==97:hits.append({'caster':struct.unpack_from('<I',p,2)[0],'spell':struct.unpack_from('<H',p,6)[0],'target':struct.unpack_from('<I',p,13)[0],'delta':struct.unpack_from('<i',p,17)[0]})
            report['skills'].append({'spell':spell,'target':target,'target_position':pos,'start':start,'end':c.position,'errors':c.errors[error:],
                'frames':dict(collections.Counter(k for k,p in events)),'hits':hits,
                'combat_hex':[{'id':k,'hex':p.hex()} for k,p in events if k in (93,94,95,96,97,98,99,123,124,108)]})
            if target not in c.dead:gm(c,f'kill {target}')
            fixtures.discard(target);c.drain(.3)
        report['completed']=True
    except Exception as exc:report.update(error=str(exc),traceback=traceback.format_exc())
    finally:
        if c:
            for target in fixtures:
                try:gm(c,f'kill {target}')
                except Exception:pass
            c.close()
        secrets.token_hex=original;args.output.write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({k:v for k,v in report.items() if k!='skills'},ensure_ascii=True))
    for r in report['skills']:print(json.dumps({k:v for k,v in r.items() if k!='combat_hex'},ensure_ascii=True))
    return 0 if report['completed'] else 1
if __name__=='__main__':sys.exit(main())

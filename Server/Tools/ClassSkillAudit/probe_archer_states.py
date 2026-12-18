"""Assert actual state lifetimes and retreat on an owned WS archer."""
from pathlib import Path
import json,secrets,struct,sys,time,traceback
from probe_skills import Tracked,gm,inventory
class Timed(Tracked):
    def __init__(self):self.timeline=[];super().__init__(3)
    def track(self,k,p):
        super().track(k,p)
        if k in (46,47,48,49,116,117,118,97):self.timeline.append((time.monotonic(),k,bytes(p)))
def cast(c,spell,target=0,pos=None,serial=1):
    c.game.send(struct.pack('<HHBBIHHH',34,spell,serial,1,target,*(pos or c.position),0))
def main():
    out=Path(sys.argv[1]);r={'success':False,'gui_verified':False,'owned_disposable_role_only':True};c=None;fixtures=[]
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Timed();r['role']=c.role;gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp')
        weapon=next(i for i in inventory(c.received) if i['template']==99900070)
        c.game.send(struct.pack('<HBBBB',44,weapon['container'],weapon['slot'],0,0));assert c.wait(129)
        # Known open navigation area used by the accepted push-direction test.
        # The tiny Mir_In01 entry has a wall immediately behind its spawn.
        nx,ny=29296*4,16688*4
        gm(c,f'jump {round((nx-131072+ny)/1.4142)} {round((ny-nx+131072)/1.4142)}');c.drain(5.5)
        assert not [oid for oid in c.actors if oid>>28==0 and oid!=c.role],'Foreign player in test area'
        r['protection']=[]
        for rune in (int(sys.argv[2]) if len(sys.argv)>2 else 0,):
            # Each invocation owns a new role, preserving the real 150s CD.
            if rune:gm(c,f'equiprune 2049 {rune}')
            gm(c,'fullmp');at=len(c.timeline);cast(c,2049,serial=rune+1);c.drain(13)
            events=c.timeline[at:];adds=[(t,p) for t,k,p in events if k==116 and struct.unpack_from('<I',p,2)[0]==c.role]
            # Level60 auto-learning upgrades this skill to native rank3.
            expected={20490+rune*2:3000 if rune!=2 else 5000,20491+rune*2:12000}
            detail=[]
            for ident,duration in expected.items():
                t,p=next((t,p) for t,p in adds if struct.unpack_from('<H',p,6)[0]==ident)
                instance=struct.unpack_from('<I',p,8)[0];actual=struct.unpack_from('<I',p,16)[0]
                end=next(t2 for t2,k2,p2 in events if k2==117 and struct.unpack_from('<I',p2,6)[0]==instance)
                assert abs(actual-duration)<=70,(ident,actual,duration)
                assert abs((end-t)*1000-duration)<500,(ident,end-t,duration)
                detail.append({'aura':ident,'duration_ms':actual,'observed_ms':round((end-t)*1000)})
            r['protection'].append({'rune':rune,'states':detail})
        gm(c,'learnspell 2056 0');gm(c,'fullmp');before=set(c.npcs);gm(c,'summonnpc 5218');c.drain(.3)
        target=next(i for i,n in c.npcs.items() if i not in before and n.get('template')==5218);fixtures.append(target)
        pos=c.actors[target];start=c.position;at=len(c.timeline);cast(c,2056,target,pos,5);c.drain(3)
        movement=[{'packet':k,'hex':p.hex()} for t,k,p in c.timeline[at:] if k in (46,47,48,49) and struct.unpack_from('<I',p,2)[0]==c.role]
        r['retreat']={'start':start,'end':c.position,'target':pos,'movement':movement}
        assert c.position!=start and movement,'No authoritative retreat'
        assert not c.errors,c.errors
        r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc())
    finally:
        if c:
            r['state_packets']=[{'time':round(t-c.timeline[0][0],3),'id':k,'hex':p.hex()} for t,k,p in c.timeline] if c.timeline else []
            for target in fixtures:
                if target not in c.dead:gm(c,f'kill {target}')
            r['errors']=c.errors;c.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({k:v for k,v in r.items() if k!='state_packets'},ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

"""Four-grid target: actual prepared Heavenly move three grids then hit."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory,wait_for_private_players
from probe_archer_reactive import cast,hits
from probe_archer_mines import jump

def main():
    out=Path(sys.argv[1]);actors=[];r={'success':False,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        for lv in (60,59):
            a=Tracked(0);actors.append(a);gm(a,f'level {lv}');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3');gm(a,'additem 99900002 1')
            w=next(i for i in inventory(a.received) if i['template']==99900002 and i['container']!=0)
            a.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert a.wait(129)
            gm(a,'jump sncs1');a.game.send(struct.pack('<HH',642,0));assert a.wait(39);a.drain(.5)
        c,v=actors;r['roles']=[c.role,v.role];origin=c.position;jump(v,origin[0]+256,origin[1]+256);route=None
        wait_for_private_players(actors)
        for dx,dy in ((0,0),(128,0),(-128,0),(0,192)):
            x,y=origin[0]+dx,origin[1]+dy;valid=True
            for step in range(5):
                jump(c,x,y-step*32)
                if c.position!=(x,y-step*32):valid=False;break
                if any(o>>28!=0 and max(abs(p[0]-x),abs(p[1]-(y-step*32)))<32 for o,p in c.actors.items()):valid=False;break
            if valid:route=(x,y);break
        assert route,'No legal three-grid dash corridor'
        jump(c,*route);jump(v,route[0],route[1]-128);c.drain(.5);v.drain(.1)
        assert v.role in c.actors and max(abs(c.position[i]-v.position[i]) for i in (0,1))==128
        start=c.position;target=v.position;r['corridor']=route
        gm(c,'equiprune 1050 0');c.game.send(struct.pack('<HH',33,1050));c.drain(.5)
        at=len(c.received);cast(c,1030,v.role);c.drain(2);v.drain(.1)
        r.update(start=start,end=c.position,target_start=target,target_end=v.position,hits=hits(c.received[at:]))
        assert c.position==(start[0],start[1]-96),'Heavenly did not move exactly three legal grids'
        assert v.position==target,'Heavenly unexpectedly displaced target'
        assert any(h['caster']==c.role and h['target']==v.role and h['spell']==1450 and h['delta']<0 for h in r['hits']),'Heavenly move ended without actual target damage'
        r['errors']=[e for a in actors for e in a.errors];assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=[e for a in actors for e in a.errors])
    finally:
        for a in reversed(actors):a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

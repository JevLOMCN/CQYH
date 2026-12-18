"""Natural Beast Slaughter counter; NPC area damage and player isolation."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory,spawn_owned_npc,wait_for_private_players
from probe_archer_reactive import cast,hits
from probe_archer_mines import jump

def main():
    out=Path(sys.argv[1]);mode=sys.argv[2];actors=[];fixtures=set();c=None;r={'success':False,'mode':mode,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(0);actors.append(c);gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp');gm(c,'pk 3');gm(c,'additem 99900002 1')
        w=next(i for i in inventory(c.received) if i['template']==99900002 and i['container']!=0)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        gm(c,'equiprune 1032 5')
        if mode=='npc':
            gm(c,'god');gm(c,'jump sncs1');c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5);wait_for_private_players(actors)
            for _ in range(2):fixtures.add(spawn_owned_npc(c,951))
            targets=sorted(fixtures)
        else:
            for _ in range(2):
                v=Tracked(0);actors.append(v);gm(v,'level 59');gm(v,'fullhp');gm(v,'pk 3')
            targets=[a.role for a in actors[1:]];jump(c,29328,16688);jump(actors[1],29328,16656);jump(actors[2],29360,16656);c.drain(9);wait_for_private_players(actors)
        r['roles']=[a.role for a in actors];r['targets']=targets;r['attempts']=[];success=False
        for serial in range(1,31):
            assert not any(o in c.dead for o in targets),'Owned target died before the expected wave'
            if mode=='npc':
                a,b=[c.actors[o] for o in targets];route=None
                for dx,dy in ((0,-1),(1,-1),(1,0),(1,1),(0,1),(-1,1),(-1,0),(-1,-1)):
                    x,y=a[0]-dx*32,a[1]-dy*32;rx,ry=(b[0]-x)//32,(b[1]-y)//32
                    if not (0<=rx*dx+ry*dy<=5*(dx*dx+dy*dy) and abs(rx*dy-ry*dx)<=dx*dx+dy*dy):continue
                    jump(c,x,y)
                    if c.position==(x,y):route=(x,y);break
                assert route,'NPCs do not share a legal forward wave corridor'
            at=len(c.received);cast(c,1030,targets[0],serial);c.drain(1.4)
            for v in actors[1:]:v.drain(.05)
            actual=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['spell']==1430 and h['delta']<0]
            r['attempts'].append({'serial':serial,'position':c.position,'hits':actual})
            if mode=='npc':success={h['target'] for h in actual}>=set(targets)
            else:
                assert not any(h['target']==targets[1] for h in actual),'NPC-only wave damaged the adjacent second player'
                success=any(h['target']==targets[0] for h in actual)
            if success:break
        assert success,'Natural Beast Slaughter never produced expected actual damage'
        r['errors']=[e for a in actors for e in a.errors];assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=[e for a in actors for e in a.errors])
    finally:
        if c:
            for obj in fixtures:
                if obj not in c.dead:
                    try:gm(c,f'kill {obj}')
                    except Exception:pass
        for a in reversed(actors):a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

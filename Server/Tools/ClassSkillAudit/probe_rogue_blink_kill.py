"""True early/late NPC kills exercise the explicit Calamity kill window."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory,spawn_owned_npc
from probe_archer_mines import jump
from probe_archer_reactive import cast,hits
from probe_rogue_core import point_cast
def main():
    out=Path(sys.argv[1]);late=len(sys.argv)>2 and sys.argv[2]=='late';c=None;target=None
    r={'success':False,'late_kill':late,'window_ms_reconstruction':3000,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(2);r['role']=c.role;gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp')
        w=next(i for i in inventory(c.received) if i['template']==89900002)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        gm(c,'equiprune 1537 1');at=len(c.received);gm(c,'jump sncs1');assert any(k==41 for k,p in c.received[at:]) or c.wait(41)
        c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5)
        assert not {o for o in c.actors if o>>28==0}-{c.role},'Foreign role'
        target=spawn_owned_npc(c,5263);x,y=c.actors[target];jump(c,x,y+96);c.drain(.2)
        at=len(c.received);point_cast(c,1537,x,y+32,1);c.drain(.5)
        r['arrival']=c.position;r['arrival_hits']=[h for h in hits(c.received[at:]) if h['target']==target and h['spell']==15370]
        assert r['arrival_hits'] and target not in c.dead,'Arrival damage did not leave a live real kill fixture'
        before=len(c.errors);point_cast(c,1537,c.position[0],c.position[1]+32,2);c.drain(.2)
        assert c.errors[before:]==['Game returned error 1306'],'First Blink did not preserve its native cooldown'
        if late:c.drain(3.5)
        cast(c,1538,c.role,3);c.drain(.5);cast(c,1932,target,4);c.drain(1.7)
        assert target in c.dead,'Actual enemy killing blow absent'
        r['kill_hits']=[h for h in hits(c.received[at:]) if h['target']==target and h['spell']==1932]
        before=len(c.errors);old=c.position;point_cast(c,1537,old[0],old[1]+32,5);c.drain(.6)
        r['after_kill_errors']=c.errors[before:]
        if late:assert r['after_kill_errors']==['Game returned error 1306'],'Late kill incorrectly refreshed Blink'
        else:assert not r['after_kill_errors'] and c.position!=old,'Real kill inside window did not permit second actual Blink'
        r['errors']=c.errors;assert r['errors']==['Game returned error 1306']*(2 if late else 1),r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=c.errors if c else [])
    finally:
        if c:
            if target and target not in c.dead:
                try:gm(c,f'kill {target}')
                except Exception:pass
            c.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

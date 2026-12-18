"""A different owned attacker kills marked NPC; declaration ends immediately."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory,spawn_owned_npc
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import removed
def main():
    out=Path(sys.argv[1]);c=k=None;target=None;r={'success':False,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(2);k=Tracked(2);r['roles']=[c.role,k.role]
        for a in (c,k):
            gm(a,'level 60');gm(a,'fullhp');gm(a,'fullmp')
            w=next(i for i in inventory(a.received) if i['template']==89900002)
            a.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert a.wait(129)
            gm(a,'jump sncs1');assert a.wait(41) or any(i==41 for i,p in a.received[-12:])
            a.game.send(struct.pack('<HH',642,0));assert a.wait(39)
        assert not {o for a in (c,k) for o in a.actors if o>>28==0}-{c.role,k.role},'Foreign role'
        target=spawn_owned_npc(c,5263);r['target']=target
        x,y=c.actors[target];jump(k,x,y+32);c.drain(.1)
        cast(k,1538,k.role,1);k.drain(1.6);c.drain(.05)
        at=len(c.received);cast(c,1548,target,2);c.drain(.6);k.drain(.05)
        state=next(a for a in auras(c.received[at:],c.role) if a['aura']==15480)
        mark=next(a for a in auras(c.received[at:],target) if a['aura']==15487)
        r['owner_state']=state;r['target_mark']=mark
        cast(k,1932,target,3);k.drain(1.6);c.drain(.05)
        for n in range(3):
            if target in c.dead:break
            cast(k,1530,target,n+4);k.drain(1.6);c.drain(.05)
        assert target in c.dead,'Other owned attacker did not actually kill marked NPC'
        r['hits']=[h for h in hits(c.received[at:]) if h['caster']==k.role and h['target']==target]
        assert r['hits'],'True injury missing'
        assert removed(c.received[at:],c.role,state['instance']),'Marked target death left owner declaration active'
        assert removed(c.received[at:],target,mark['instance']),'Marked target death left target mark active'
        r['errors']=c.errors+k.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=(c.errors if c else [])+(k.errors if k else []))
    finally:
        if c and target and target not in c.dead:
            try:gm(c,f'kill {target}')
            except Exception:pass
        for a in (k,c):
            if a:a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

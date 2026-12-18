"""Real injury/healing and reference non-allied-player proximity reveal."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import removed

def main():
    out=Path(sys.argv[1]);c=v=None;r={'success':False,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex
    secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    def hp(who):return next(struct.unpack_from('<ii',p,6) for k,p in reversed(who.received) if k==78 and struct.unpack_from('<I',p,2)[0]==who.role)
    try:
        c=Tracked(2);v=Tracked(6);r.update(rogue=c.role,other=v.role)
        for who,level,item in ((c,60,89900002),(v,59,99900199)):
            gm(who,f'level {level}');gm(who,'fullhp');gm(who,'fullmp');gm(who,'pk 3')
            weapon=next(i for i in inventory(who.received) if i['template']==item)
            who.game.send(struct.pack('<HBBBB',44,weapon['container'],weapon['slot'],0,0));assert who.wait(129)
        gm(c,'equiprune 1532 3');jump(c,29328,16688);jump(v,29328,16528);c.drain(9);v.drain(.1)
        assert not {o for who in (c,v) for o in who.actors if o>>28==0}-{c.role,v.role},'Foreign role'
        at=len(c.received);cast(v,3201,c.role);v.drain(1.2);c.drain(.1)
        assert any(h['caster']==v.role and h['target']==c.role and h['delta']<0 for h in hits(c.received[at:])), 'No actual injury'
        before,maximum=hp(c);assert before<maximum
        # Peace mode cannot make an unrelated player a stealth ally.
        gm(c,'pk 0');gm(v,'pk 0')
        at=len(c.received);cast(c,1532,c.role);c.drain(.4)
        state=next(a for a in auras(c.received[at:],c.role) if a['aura']==15325)
        after,_=hp(c);r.update(hp_before=before,hp_after=after,max_hp=maximum,stealth=state)
        assert after>before,'Inexhaustible did not restore actual injured HP'
        assert not removed(c.received[at:],c.role,state['instance']),'Distant player wrongly revealed Stealth'
        jump(v,c.position[0],c.position[1]-64);c.drain(.6);v.drain(.1)
        r['near_positions']={'rogue':c.position,'other':v.position}
        assert removed(c.received[at:],c.role,state['instance']),'Nearby unrelated player did not reveal Stealth in Peace mode'
        r['errors']=c.errors+v.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc())
    finally:
        for who in (v,c):
            if who:who.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

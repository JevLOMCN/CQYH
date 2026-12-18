"""Sacrifice heals actual PvP injury and bounded extension expires after attacks stop."""
from pathlib import Path
import json,secrets,struct,sys,time,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import removed

def hp(c):return next(struct.unpack_from('<ii',p,6) for k,p in reversed(c.received) if k==78 and struct.unpack_from('<I',p,2)[0]==c.role)
def main():
    out=Path(sys.argv[1]);rune=int(sys.argv[2]);c=v=None;r={'success':False,'rune':rune,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(2);v=Tracked(6);r.update(rogue=c.role,victim=v.role)
        for who,level,item in ((c,60,89900002),(v,59,99900199)):
            gm(who,f'level {level}');gm(who,'fullhp');gm(who,'fullmp');gm(who,'pk 3')
            weapon=next(i for i in inventory(who.received) if i['template']==item)
            who.game.send(struct.pack('<HBBBB',44,weapon['container'],weapon['slot'],0,0));assert who.wait(129)
        gm(c,f'equiprune 1545 {rune}');jump(c,29328,16688);jump(v,29328,16656);c.drain(9);v.drain(.1)
        assert not {o for who in (c,v) for o in who.actors if o>>28==0}-{c.role,v.role},'Foreign role'
        at=len(c.received)
        for serial in (1,2,3):cast(v,3201,c.role,serial);v.drain(1.9);c.drain(.05)
        assert sum(h['caster']==v.role and h['target']==c.role and h['delta']<0 for h in hits(c.received[at:]))>=2,'Actual injury missing'
        before,maximum=hp(c);assert before<maximum;r['hp_before']=before
        at=len(c.received);cast(c,1545,c.role);c.drain(1.6)
        state=next(a for a in auras(c.received[at:],c.role) if a['aura']==(15450,15452,15454,15457)[rune]);r['state']=state
        assert state['duration']==(7000 if rune==3 else 5000)
        for serial in range(3 if rune==2 else 1):cast(c,1530,v.role,10+serial);c.drain(1.6);v.drain(.05)
        r['hits']=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['target']==v.role and h['delta']<0]
        assert r['hits'],'No successful PvP attack'
        after,_=hp(c);r['hp_after']=after;assert after>before,'Sacrifice did not heal actual missing HP'
        if rune==2:
            assert not removed(c.received[at:],c.role,state['instance']),'Sacrifice expired despite repeated attacks'
            updates=[p for k,p in c.received[at:] if k==118 and struct.unpack_from('<I',p,2)[0]==c.role]
            r['remaining_updates']=[struct.unpack_from('<I',p,17)[0] for p in updates]
            assert updates,'No native aura duration updates'
            assert all(x<=5000 for x in r['remaining_updates']),'Extension exceeded remaining-duration cap'
        c.drain(8)
        assert removed(c.received[at:],c.role,state['instance']),'Sacrifice does not expire after attacks stop'
        r['caster_errors']=c.errors;r['victim_errors']=v.errors
        r['errors']=c.errors+v.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc())
    finally:
        for who in (v,c):
            if who:who.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

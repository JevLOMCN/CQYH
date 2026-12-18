"""Two owned Assassins mark one enemy; one finisher must preserve the other's state."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import removed
def main():
    out=Path(sys.argv[1]);a=b=v=None;r={'success':False,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        a=Tracked(2);b=Tracked(2);v=Tracked(0);r['roles']=[a.role,b.role,v.role]
        for who in (a,b,v):
            gm(who,'level 60' if who!=v else 'level 59');gm(who,'fullhp');gm(who,'fullmp');gm(who,'pk 3')
            if who!=v:
                weapon=next(i for i in inventory(who.received) if i['template']==89900002)
                who.game.send(struct.pack('<HBBBB',44,weapon['container'],weapon['slot'],0,0));assert who.wait(129)
                gm(who,'equiprune 1548 1')
        jump(v,29328,16656);jump(a,29328,16688);jump(b,29360,16656);a.drain(9);b.drain(.05);v.drain(.05)
        assert not {o for who in (a,b,v) for o in who.actors if o>>28==0}-{a.role,b.role,v.role},'Foreign role'
        at=len(a.received);cast(a,1548,v.role);cast(b,1548,v.role);a.drain(2.2);b.drain(.05);v.drain(.05)
        marks={state['caster']:state for state in auras(a.received[at:],v.role) if state['aura']==15438}
        r['marks']=marks;assert {a.role,b.role}<=set(marks),'Same-ID marks from different Assassins did not coexist'
        own=next(state for state in auras(a.received[at:],a.role) if state['aura']==15400)
        r['a_hits']=[];r['b_all_hits']=[];counter=None
        for i in range(6):
            shot=len(a.received);bshot=len(b.received)
            if counter is None:cast(b,1530,v.role,30+i)
            cast(a,1530,v.role,10+i);a.drain(1.55);b.drain(.05);v.drain(.05)
            r['a_hits']+= [h for h in hits(a.received[shot:]) if h['caster']==a.role and h['target']==v.role and h['delta']<0]
            r['b_all_hits'] += [h for h in hits(b.received[bshot:]) if h['caster']==b.role and h['target']==v.role]
            counter=next((s for s in auras(b.received[at:],b.role) if s['aura']==15404),None)
            if removed(a.received[at:],a.role,own['instance']):break
        assert len(r['a_hits'])==4,'First Assassin did not finish four successful attacks in window'
        assert removed(a.received[at:],v.role,marks[a.role]['instance']),'Finisher failed to remove own mark'
        assert not removed(a.received[at:],v.role,marks[b.role]['instance']),'Finisher cleared another Assassin mark'
        r['b_counter']=counter
        assert any(-h['delta']>=25 for h in r['b_all_hits']),'Other Assassin lost declaration damage'
        assert counter and not removed(b.received[at:],b.role,counter['instance']),'Other Assassin counter did not advance/survive independently'
        r['errors']=a.errors+b.errors+v.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:
        r.update(error=str(exc),traceback=traceback.format_exc())
        r['role_errors']={who.role:who.errors for who in (a,b,v) if who}
        if b:r['b_packets']=[{'id':k,'hex':p.hex()} for k,p in b.received[-250:] if k in (44,94,96,97)]
    finally:
        for who in (v,b,a):
            if who:who.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

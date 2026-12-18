"""Actual Cold dash, guaranteed target cripple and bounded speed continuation."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import attributes,removed
def main():
    out=Path(sys.argv[1]);rune=int(sys.argv[2]);c=v=None;r={'success':False,'rune':rune,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(2);v=Tracked(0);r['roles']=[c.role,v.role]
        for a in (c,v):gm(a,'level 60' if a==c else 'level 59');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3')
        w=next(i for i in inventory(c.received) if i['template']==89900002)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        gm(c,f'equiprune 1538 {rune}');jump(c,29328,16688);jump(v,29328,16592 if rune<=1 else 16656)
        c.drain(9);v.drain(.05)
        assert not {o for a in (c,v) for o in a.actors if o>>28==0}-{c.role,v.role},'Foreign role'
        baseline=attributes(c.received);at=len(c.received);vt=len(v.received);cast(c,1538,c.role);c.drain(1.6);v.drain(.05)
        states=auras(c.received[at:],c.role);r['cold_states']=states
        ready=next(a for a in states if a['aura']==(15382 if rune<=1 else 15381))
        before=c.position;shot=len(c.received);cast(c,1930,v.role,2);c.drain(1.6);v.drain(.05)
        r['critical_hits']=[h for h in hits(c.received[shot:]) if h['caster']==c.role and h['target']==v.role and h['spell']==1930]
        assert r['critical_hits'] and any(h['delta']<0 for h in r['critical_hits']),'ColdCritical did not actually damage'
        if rune<=1:
            r['dash']={'before':before,'after':c.position,'target':v.position}
            assert before!=c.position and max(abs(a-b) for a,b in zip(c.position,v.position))<=32,'ColdCritical failed native target approach'
            assert any(k==49 and struct.unpack_from('<I',p,2)[0]==c.role for k,p in c.received[shot:]),'Dash lacks native49'
            assert not any(k in (33,39,41) for k,p in c.received[shot:]),'Dash reentered scene'
            assert removed(c.received[shot:],c.role,ready['instance']),'Dash marker not consumed'
            assert any(a['aura']==15386 for a in auras(c.received[shot:],c.role)),'Dash presentation absent'
        elif rune==2:
            debuff=next(a for a in auras(c.received[shot:],v.role) if a['aura']==15331);r['cripple']=debuff
            assert debuff['duration']==4000 and debuff['caster']==c.role,'GuaranteedCripple duration/source incorrect'
            assert not any(a['aura']==15331 for a in auras(c.received[shot:],c.role)),'Critical crippled its owner'
            assert removed(c.received[shot:],c.role,ready['instance']),'Cripple pending state not consumed'
            c.drain(4.2);v.drain(.05);assert removed(v.received[vt:],v.role,debuff['instance']),'Cripple failed to expire'
        else:
            r['baseline_speed']=baseline;r['fast_speed']=attributes(c.received)
            assert r['fast_speed'][18]<baseline[18] and r['fast_speed'][19]<baseline[19],'Cold movement speed did not improve'
            cast(c,1931,v.role,3);c.drain(.8);v.drain(.05)
            assert not removed(c.received[at:],c.role,ready['instance']),'Speed expired despite actual player hits'
            updates=[struct.unpack_from('<I',p,17)[0] for k,p in c.received[at:] if k==118 and struct.unpack_from('<I',p,2)[0]==c.role and struct.unpack_from('<I',p,8)[0]==ready['instance']]
            r['remaining_updates']=updates;assert updates and all(x<=3000 for x in updates),'Speed extension missing or exceeds3sremaining'
            c.drain(4);v.drain(.05);assert removed(c.received[at:],c.role,ready['instance']),'Speed never expired'
            restored=attributes(c.received);r['restored_speed']=restored
            assert restored[18]==baseline[18] and restored[19]==baseline[19],'Speed failed rollback'
        r['errors']=c.errors+v.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:
        r.update(error=str(exc),traceback=traceback.format_exc())
        if c:r['errors']=c.errors;r['recent']=[{'id':k,'hex':p.hex()} for k,p in c.received[-70:] if k in (44,49,94,96,97,116,117,118)]
    finally:
        for a in (v,c):
            if a:a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

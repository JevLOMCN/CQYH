"""Actual Dart delay, recall movement without CD reset, and one-hop spread."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import attributes,removed
def mana(c):return next(struct.unpack_from('<i',p,2)[0] for k,p in reversed(c.received) if k==79)
def main():
    out=Path(sys.argv[1]);rune=int(sys.argv[2]);c=v=w=x=None;r={'success':False,'rune':rune,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(2);v=Tracked(0)
        if rune==2:w=Tracked(0);x=Tracked(0)
        actors=[a for a in (c,v,w,x) if a];r['roles']=[a.role for a in actors]
        for a in actors:
            gm(a,'level 60' if a==c else 'level 59');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3')
        weapon=next(i for i in inventory(c.received) if i['template']==89900002)
        c.game.send(struct.pack('<HBBBB',44,weapon['container'],weapon['slot'],0,0));assert c.wait(129)
        gm(c,f'equiprune 1541 {rune}');jump(c,29328,16688);jump(v,29328,16560)
        if w:jump(w,29360,16560);jump(x,29392,16560)
        c.drain(9)
        for a in actors[1:]:a.drain(.05)
        assert not {o for a in actors for o in a.actors if o>>28==0}-{a.role for a in actors},'Foreign role'
        baseline=attributes(v.received);at=len(c.received);vt=len(v.received);cast(c,1541,v.role);c.drain(2.2);v.drain(.05)
        r['hits']=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['target']==v.role and h['delta']<0]
        assert len(r['hits'])==1,'Dart did not produce actual initial damage (inspect normal dodge before changing gameplay)'
        delay=next(a for a in auras(c.received[at:],v.role) if a['aura']==(15414 if rune==2 else 15410));r['delay']=delay
        assert delay['duration']==4000
        assert not any(a['aura']==15411 for a in auras(c.received[at:],v.role)),'Dart slowed immediately'
        r['cast_packets']=[p.hex() for k,p in c.received[at:] if k==94]
        if rune==1:
            mark=next(a for a in auras(c.received[at:],c.role) if a['aura']==15412);before=c.position;mp=mana(c);recall=len(c.received)
            recall_skill=1541 if len(sys.argv)>3 and sys.argv[3]=='alias' else 1934
            cast(c,recall_skill,v.role if recall_skill==1541 else 0,2);c.drain(.9);v.drain(.05)
            r['recall']={'request_spell':recall_skill,'before':before,'after':c.position,'target':v.position,'mp_before':mp,'mp_after':mana(c)}
            assert c.position!=before and max(abs(a-b) for a,b in zip(c.position,v.position))<=32,'Recall did not move next to exact hit target'
            assert any(k==44 and struct.unpack_from('<I',p,2)[0]==c.role for k,p in c.received[recall:]),'Recall lacks authoritative position synchronization'
            assert not any(k in (33,39,41) for k,p in c.received[recall:]),'Recall removed/reentered actor'
            assert not [h for h in hits(c.received[recall:]) if h['caster']==c.role and h['target']==v.role],'Recall threw an extra damage dart'
            assert mana(c)==mp and removed(c.received[recall:],c.role,mark['instance']),'Recall charged MP or did not consume once'
            errors=len(c.errors);cast(c,1541,v.role,3);c.drain(.3)
            r['cooldown_rejection']=c.errors[errors:];assert r['cooldown_rejection']==['Game returned error 1306'],'Recall reset/bypassed original throw CD after consumption'
            assert errors==0 and not v.errors,(c.errors,v.errors)
            if recall_skill==1934:
                errors=len(c.errors);cast(c,1934,0,4);c.drain(.3)
                r['consumed_recall_rejection']=c.errors[errors:]
                assert r['consumed_recall_rejection']==['Game returned error 1294'],'Unmarked Pursuit accepted'
        else:
            c.drain(1);v.drain(.05)
            assert not any(a['aura']==15411 for a in auras(c.received[at:],v.role)),'Delay activated before4s after hit'
            c.drain(2);v.drain(.05)
            slow=next(a for a in auras(c.received[at:],v.role) if a['aura']==15411);r['slow']=slow
            changed=attributes(v.received);r['speed_before']=baseline;r['speed_slow']=changed
            assert changed[19]>baseline[19] and changed[18]==baseline[18],'Dart run-only slow missing or changes walking'
            if w:
                w.drain(.05);x.drain(.05)
                assert any(a['aura']==15413 for a in auras(c.received[at:],w.role)),'No one-hop spread mark'
                c.drain(11);w.drain(.05);x.drain(.05);v.drain(.05)
                assert any(a['aura']==15411 for a in auras(c.received[at:],w.role)),'Propagated dart never slowed'
                assert not any(a['aura'] in (15410,15411,15413,15414) for a in auras(c.received[at:],x.role)),'Dart spread recursively'
            else:c.drain(6.5);v.drain(.05)
            restored=attributes(v.received);r['speed_restored']=restored
            assert restored[19]==baseline[19],'Dart slow did not rollback'
            r['errors']=[e for a in actors for e in a.errors];assert not r['errors'],r['errors']
        r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc())
    finally:
        for a in (x,w,v,c):
            if a:a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

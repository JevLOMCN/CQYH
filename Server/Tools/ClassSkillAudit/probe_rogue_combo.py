"""Real owned-player combo casting, marker consumption and parent-rank checks."""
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
    try:
        c=Tracked(2);v=Tracked(0);r.update(rogue=c.role,victim=v.role)
        for who,level in ((c,60),(v,59)):
            gm(who,f'level {level}');gm(who,'fullhp');gm(who,'fullmp');gm(who,'pk 3')
        weapon=next(i for i in inventory(c.received) if i['template']==89900002)
        c.game.send(struct.pack('<HBBBB',44,weapon['container'],weapon['slot'],0,0));assert c.wait(129)
        jump(c,29328,16688);jump(v,29328,16656);c.drain(9);v.drain(.1)
        assert not {o for who in (c,v) for o in who.actors if o>>28==0}-{c.role,v.role},'Foreign role'
        at=len(c.received);errors=len(c.errors);cast(c,1930,v.role);c.drain(1)
        r['unready_rejection']=c.errors[errors:]
        assert r['unready_rejection'] and not hits(c.received[at:]),'Unready hidden attack was accepted'
        allowed=len(c.errors)
        if len(sys.argv)>2 and sys.argv[2]=='natural':
            gm(c,'equiprune 1535 4');at=len(c.received);ready={}
            for n in range(32):
                cast(c,1530,v.role,10+n);c.drain(1.6);v.drain(.05)
                ready={a['aura']:a for a in auras(c.received[at:],c.role)}
                if 15310 in ready:break
            r['natural_attacks']=n+1;r['natural_ready']=ready
            assert 15310 in ready,'No normal-probability critical readiness after32attacks'
            at=len(c.received);cast(c,1930,v.role,50);c.drain(2);v.drain(.1)
            r['natural_critical_hits']=hits(c.received[at:])
            assert any(h['spell']==1930 and h['delta']<0 for h in r['natural_critical_hits'])
            assert removed(c.received[at:],c.role,ready[15310]['instance'])
            assert any(a['aura']==15350 for a in auras(c.received[at:],c.role)),'Blazing seal did not guarantee Flame readiness'
            assert len(c.errors)==allowed and not v.errors,(c.errors,v.errors)
            r['success']=True
            return 0
        at=len(c.received);cast(c,1538,c.role);c.drain(.6)
        ready={a['aura']:a for a in auras(c.received[at:],c.role)};r['coldblood']=ready
        assert {15380,15310,15350,15390}<=set(ready),'Coldblood did not ready all learned stages'
        r['stages']=[]
        for serial,(skill,marker) in enumerate(((1930,15310),(1931,15350),(1932,15390)),3):
            at=len(c.received);cast(c,skill,v.role,serial);c.drain(2);v.drain(.1)
            stage={'skill':skill,'hits':[h for h in hits(c.received[at:]) if h['caster']==c.role and h['target']==v.role],
                'consumed':removed(c.received[at:],c.role,ready[marker]['instance'])}
            r['stages'].append(stage)
            assert stage['consumed'],'Ready marker not consumed'
            assert any(h['spell']==skill and h['delta']<0 for h in stage['hits']),('No actual combo damage',stage)
        assert removed(c.received,c.role,ready[15380]['instance']),'FireScythe did not consume Coldblood'
        errors=len(c.errors);cast(c,1932,v.role,7);c.drain(1)
        r['repeat_rejection']=c.errors[errors:];assert r['repeat_rejection'],'Consumed attack could be repeated without a marker'
        assert len(c.errors)==allowed+len(r['repeat_rejection']),(c.errors,v.errors)
        assert not v.errors,v.errors
        r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc())
    finally:
        for who in (v,c):
            if who:who.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

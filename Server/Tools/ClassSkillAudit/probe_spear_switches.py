"""Actual WS33 toggles and normal1200 follow-up replacement on owned roles."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_reactive import cast,auras,hits
from probe_archer_mines import jump
from probe_rogue_core import removed
def main():
    out=Path(sys.argv[1]);mode=sys.argv[2];c=v=None
    r={'success':False,'mode':mode,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(5);v=Tracked(0);r.update(role=c.role,victim=v.role)
        for a,level in ((c,60),(v,59)):
            gm(a,f'level {level}');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3')
        w=next(i for i in inventory(c.received) if i['template']==99900100)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        jump(c,29328,16688);jump(v,29328,16592 if mode=='cloud' else 16656);c.drain(9);v.drain(.1)
        assert not {o for a in (c,v) for o in a.actors if o>>28==0}-{c.role,v.role},'Foreign role'
        if mode=='cloud':cast(c,1206,c.role);c.drain(1.5)
        skill={'sweep':1203,'dragon':1208,'cloud':1210}[mode]
        mark={'sweep':12030,'dragon':12080,'cloud':12100}[mode]
        at=len(c.received);c.game.send(struct.pack('<HH',33,skill));c.drain(1.5)
        states=auras(c.received[at:],c.role);r['enabled']=states
        state=next(a for a in states if a['aura']==mark)
        assert not any(h['caster']==c.role and h['delta']<0 for h in hits(c.received[at:])),'Enabling toggle inflicted immediate damage'
        start=c.position;cast(c,1200,v.role,2);c.drain(1.6);v.drain(.1)
        if mode=='sweep':
            assert any(a['aura']==12031 for a in auras(c.received[at:],c.role)),'Sweep second phase absent'
            cast(c,1200,v.role,3);c.drain(1.6);v.drain(.1)
            r['hits']=hits(c.received[at:]);assert {1600,1601}<={h['spell'] for h in r['hits'] if h['caster']==c.role and h['target']==v.role and h['delta']<0},'Normal attacks did not execute both Sweep phases'
            c.game.send(struct.pack('<HH',33,1203));c.drain(.5);assert removed(c.received[at:],c.role,state['instance']),'Sweep toggle failed to turn off'
        else:
            expected=1602 if mode=='dragon' else 1603;r['hits']=hits(c.received[at:]);r.update(start=start,end=c.position)
            assert any(h['caster']==c.role and h['spell']==expected and h['target']==v.role and h['delta']<0 for h in r['hits']),'Ready skill did not replace real normal attack'
            assert removed(c.received[at:],c.role,state['instance']),'Readiness was not consumed'
            if mode=='cloud':assert c.position!=start,'Fury Cloud did not actually approach target'
        c.game.send(struct.pack('<HI',1007,0x5721));assert c.wait(1010),'Skill disconnected role'
        r['errors']=c.errors+v.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=(c.errors if c else [])+(v.errors if v else []))
    finally:
        for a in (v,c):
            if a:a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

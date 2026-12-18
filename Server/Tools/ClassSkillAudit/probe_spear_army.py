"""Finite real Army Soul child hits follow only the owner's main target."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import removed
def main():
    out=Path(sys.argv[1]);rune=int(sys.argv[2]);c=v=None
    r={'success':False,'rune':rune,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(5);v=Tracked(0);r['roles']=[c.role,v.role]
        for a,level in ((c,60),(v,59)):
            gm(a,f'level {level}');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3')
        w=next(i for i in inventory(c.received) if i['template']==99900100)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        if rune:gm(c,f'equiprune 1214 {rune}')
        jump(c,29328,16688);jump(v,29328,16656);c.drain(9);v.drain(.1)
        assert not {o for a in (c,v) for o in a.actors if o>>28==0}-{c.role,v.role},'Foreign role'
        at=len(c.received);cast(c,1214,c.role);c.drain(1)
        state=next(a for a in auras(c.received[at:],c.role) if a['aura']==12140+rune);r['state']=state
        count=12 if rune==1 else 8
        assert state['duration']==(25000 if rune==1 else 20000)
        for serial in range(2,count+3):cast(c,1200,v.role,serial);c.drain(1.4);v.drain(.05)
        r['children']=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['spell']==12140+rune]
        assert len(r['children'])==count,'Army Soul actual finite attack count wrong'
        assert all(h['target']==v.role and h['delta']<0 for h in r['children']),'Army Soul wrong target or no real damage'
        assert removed(c.received[at:],c.role,state['instance']),'Army Soul did not disappear after consuming attacks'
        mark=len(c.received);cast(c,1200,v.role,30);c.drain(1.5)
        assert not any(h['spell'] in range(12140,12145) for h in hits(c.received[mark:])),'Exhausted Soul kept attacking'
        c.game.send(struct.pack('<HI',1007,0x5751));assert c.wait(1010),'Army Soul disconnected role'
        r['errors']=c.errors+v.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=(c.errors if c else [])+(v.errors if v else []))
    finally:
        for a in (v,c):
            if a:a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

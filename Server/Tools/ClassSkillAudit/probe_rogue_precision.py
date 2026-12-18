"""Natural Precision marks and actual1933 one-time multi-hit consumption."""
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
        c=Tracked(2);v=Tracked(0);r['roles']=[c.role,v.role]
        for a in (c,v):
            gm(a,'level 60' if a==c else 'level 59');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3')
        w=next(i for i in inventory(c.received) if i['template']==89900002)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        gm(c,f'equiprune 1534 {rune}');jump(c,29328,16688);jump(v,29328,16656);c.drain(9);v.drain(.1)
        assert not {o for a in (c,v) for o in a.actors if o>>28==0}-{c.role,v.role},'Foreign role'
        errors=len(c.errors);cast(c,1933,v.role);c.drain(.4)
        assert c.errors[errors:]==['Game returned error 1294'],'Unmarked1933accepted'
        r['attempts']=[];mark=15345 if rune==5 else 15342;ready=None;start=len(c.received)
        for n in range(int(sys.argv[3]) if len(sys.argv)>3 else 90):
            if n and n%12==0:gm(v,'fullhp')
            at=len(c.received);cast(c,1530,v.role,n+2);c.drain(1.6);v.drain(.05)
            actual=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['target']==v.role]
            assert all(abs(h['delta'])<200 for h in actual),'Precision probability used as flat damage'
            states=auras(c.received[at:],c.role);r['attempts'].append({'hits':actual,'states':states})
            if n%5==0:out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
            ready=next((a for a in states if a['aura']==mark),None)
            if ready:break
        assert ready,'No naturally generated Precision ready state'
        if rune==4:
            updates=[p[12] for k,p in c.received[start:] if k==118 and struct.unpack_from('<I',p,2)[0]==c.role]
            r['stack_updates']=updates;assert 4 in updates,'BloodShadow did not build independent stacks'
        gm(v,'fullhp');at=len(c.received);cast(c,1933,v.role,100);c.drain(2.5);v.drain(.1)
        r['combo_hits']=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['target']==v.role and h['spell']==1933]
        assert len(r['combo_hits'])==(2 if rune==5 else 5),'Incorrect1933actualhitcount'
        assert any(h['delta']<0 for h in r['combo_hits']),'1933didnotdamage'
        assert removed(c.received[at:],c.role,ready['instance']),'1933didnotconsumereadymark'
        errors=len(c.errors);cast(c,1933,v.role,101);c.drain(.4)
        assert c.errors[errors:]==['Game returned error 1294'],'1933markreused'
        r['errors']=c.errors;r['victim_errors']=v.errors
        assert c.errors==['Game returned error 1294']*2 and not v.errors,(c.errors,v.errors)
        r['success']=True
    except Exception as exc:
        r.update(error=str(exc),traceback=traceback.format_exc())
        if c:r['errors']=c.errors;r['recent']=[{'id':k,'hex':p.hex()} for k,p in c.received[-60:] if k in (93,94,96,97,99,108,116,118)]
    finally:
        for a in (v,c):
            if a:a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

"""Restraint procs naturally; accepted Kick triggers six-second selective lock."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import removed

def main():
    out=Path(sys.argv[1]);c=v=None;r={'success':False,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(2);v=Tracked(2);r['roles']=[c.role,v.role]
        for a in (c,v):
            gm(a,'level 60' if a==c else 'level 59');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3')
            w=next(i for i in inventory(a.received) if i['template']==89900002)
            a.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert a.wait(129)
        gm(c,'equiprune 1533 3');jump(c,29328,16688);jump(v,29328,16656);c.drain(9);v.drain(.1)
        assert not {o for a in (c,v) for o in a.actors if o>>28==0}-{c.role,v.role},'Foreign role'
        cast(c,1533,c.role,1);c.drain(.6)
        r['attempts']=[]
        for n in range(45):
            at=len(c.received);cast(c,1530,v.role,n+2);c.drain(1.6);v.drain(.05)
            states=auras(c.received[at:],v.role);r['attempts'].append({'hits':hits(c.received[at:]),'states':states})
            if any(a['aura']==15336 and a['caster']==c.role for a in states):break
        else:raise AssertionError('No natural Restraint proc in45normal attacks')
        start=len(v.received);cast(v,1536,c.role,70);v.drain(1.7);c.drain(.05)
        state=next(a for a in auras(v.received[start:],v.role) if a['aura']==15337)
        r['paralysis']=state;assert state['caster']==c.role and state['duration']==6000
        before=len(v.errors);cast(v,1536,c.role,71);v.drain(.25)
        r['restricted_errors']=v.errors[before:];assert r['restricted_errors']==['Game returned error 1293']
        before=len(v.errors);cast(v,1538,v.role,72);v.drain(1.6)
        assert not v.errors[before:],'Selective paralysis incorrectly blocks Coldblood'
        v.drain(5);assert removed(v.received[start:],v.role,state['instance']),'Paralysis did not expire'
        before=len(v.errors);cast(v,1536,c.role,73);v.drain(.3)
        r['after_expiry_errors']=v.errors[before:]
        assert r['after_expiry_errors']!=['Game returned error 1293'],'Expired paralysis still restricts Kick'
        # Native Kick cooldown/target checks still apply; only the explicit
        # test rejections are allowed, never silently suppress other errors.
        expected=r['restricted_errors']+r['after_expiry_errors']
        r['errors']=c.errors+v.errors;assert r['errors']==expected,r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=(c.errors if c else [])+(v.errors if v else []))
    finally:
        for a in (v,c):
            if a:a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

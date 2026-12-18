"""Real incoming damage before/during Blade Armor, without invincibility."""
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
        c=Tracked(2);v=Tracked(6);r['roles']=[c.role,v.role]
        for a,item in ((c,89900002),(v,99900199)):
            gm(a,'level 60' if a==c else 'level 59');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3')
            w=next(i for i in inventory(a.received) if i['template']==item)
            a.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert a.wait(129)
        gm(c,'equiprune 1547 2');jump(c,29328,16688);jump(v,29328,16656);c.drain(9);v.drain(.1)
        assert not {o for a in (c,v) for o in a.actors if o>>28==0}-{c.role,v.role},'Foreign role'
        r['baseline']=[];r['protected']=[]
        for n in range(4):
            at=len(c.received);cast(v,3201,c.role,n+1);v.drain(1.9);c.drain(.05)
            r['baseline'] += [-h['delta'] for h in hits(c.received[at:]) if h['caster']==v.role and h['target']==c.role and h['spell'] in (3201,32010,32011) and h['delta']<0]
        at=len(c.received);cast(c,1547,c.role,6);c.drain(.6)
        state=next(a for a in auras(c.received[at:],c.role) if a['aura']==15472);r['armor']=state
        for n in range(3):
            shot=len(c.received);cast(v,3201,c.role,n+7);v.drain(1.9);c.drain(.05)
            assert not removed(c.received[at:],c.role,state['instance']),'Armor expired during protected samples'
            r['protected'] += [-h['delta'] for h in hits(c.received[shot:]) if h['caster']==v.role and h['target']==c.role and h['spell'] in (3201,32010,32011) and h['delta']<0]
        assert len(r['baseline'])>=3 and len(r['protected'])==3,'Missing enough actual incoming damage settlements'
        assert sum(r['protected'])/len(r['protected'])<sum(r['baseline'])/len(r['baseline'])*.97,'Blade Armor did not reduce incoming real damage'
        c.drain(3);assert removed(c.received[at:],c.role,state['instance']),'Blade Armor did not expire'
        r['errors']=c.errors+v.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=(c.errors if c else [])+(v.errors if v else []))
    finally:
        for a in (v,c):
            if a:a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

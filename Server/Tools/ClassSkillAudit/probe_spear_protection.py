"""Real incoming PvP hits prove shield absorption; aura stats prove rollback."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import removed,attributes
from probe_rogue_sacrifice import hp
def main():
    out=Path(sys.argv[1]);mode=sys.argv[2];c=v=None;r={'success':False,'mode':mode,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(5);v=Tracked(6);r['roles']=[c.role,v.role]
        for a,level,item in ((c,60,99900100),(v,59,99900199)):
            gm(a,f'level {level}');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3')
            w=next(i for i in inventory(a.received) if i['template']==item)
            a.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert a.wait(129)
        jump(c,29328,16688);jump(v,29328,16592);c.drain(9);v.drain(.1)
        assert not {o for a in (c,v) for o in a.actors if o>>28==0}-{c.role,v.role},'Foreign role'
        if mode=='dodge':
            gm(c,'equiprune 1213 3');base=attributes(c.received);at=len(c.received);cast(c,1213,c.role);c.drain(1)
            state=next(a for a in auras(c.received[at:],c.role) if a['aura']==12133);r['state']=state
            assert attributes(c.received)[22]==base[22]+2000,'Parry MagicDodge missing'
            c.drain(8);assert removed(c.received[at:],c.role,state['instance'])
            assert attributes(c.received)[22]==base[22],'MagicDodge did not roll back'
        else:
            at=len(c.received)
            for n in range(3):cast(v,3201,c.role,n+1);v.drain(1.6);c.drain(.05)
            r['baseline']=[h for h in hits(c.received[at:]) if h['caster']==v.role and h['target']==c.role and h['delta']<0]
            assert len(r['baseline'])>=2,'No real incoming baseline'
            gm(c,'fullhp');before=hp(c)[0];at=len(c.received);cast(c,1209,c.role);c.drain(.8)
            state=next(a for a in auras(c.received[at:],c.role) if a['aura']==12090);r['state']=state
            for n in range(2):cast(v,3201,c.role,n+5);v.drain(1.6);c.drain(.05)
            r['protected']= [h for h in hits(c.received[at:]) if h['caster']==v.role and h['target']==c.role]
            assert len(r['protected'])>=2 and all(h['delta']==0 for h in r['protected']),'Real shield did not absorb incoming attacks'
            assert hp(c)[0]>=before,'HP lost despite unexhausted shield'
            c.drain(4);assert removed(c.received[at:],c.role,state['instance']),'Armor did not expire'
            at=len(c.received);cast(v,3201,c.role,9);v.drain(1.6);c.drain(.05)
            r['after']=[h for h in hits(c.received[at:]) if h['caster']==v.role and h['target']==c.role and h['delta']<0]
            assert r['after'],'Expired shield continued absorbing'
        r['errors']=c.errors+v.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=(c.errors if c else [])+(v.errors if v else []))
    finally:
        for a in (v,c):
            if a:a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

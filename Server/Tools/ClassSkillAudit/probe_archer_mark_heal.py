"""Spirit Drain must heal an injured attacker once across a rapid arrow burst."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump
from probe_archer_reactive import cast,hits

def main():
    out=Path(sys.argv[1]);c=v=None
    r={'success':False,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex
    secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    def hp(who):
        return next(struct.unpack_from('<ii',p,6) for k,p in reversed(who.received) if k==78 and struct.unpack_from('<I',p,2)[0]==who.role)
    try:
        c=Tracked(3);v=Tracked(6);r.update(archer=c.role,victim=v.role)
        for who,level,item in ((c,60,99900070),(v,59,99900199)):
            gm(who,f'level {level}');gm(who,'fullhp');gm(who,'fullmp');gm(who,'pk 3')
            weapon=next(i for i in inventory(who.received) if i['template']==item)
            who.game.send(struct.pack('<HBBBB',44,weapon['container'],weapon['slot'],0,0));assert who.wait(129)
        gm(c,'equiprune 2044 2');jump(c,29328,16688);jump(v,29328,16592);c.drain(9);v.drain(.1)
        assert not {o for who in (c,v) for o in who.actors if o>>28==0}-{c.role,v.role},'Foreign role'
        mark=len(c.received);cast(v,3201,c.role);v.drain(1.2);c.drain(.1)
        assert any(h['caster']==v.role and h['target']==c.role and h['delta']<0 for h in hits(c.received[mark:])),'No real injury'
        before,maximum=hp(c);assert before<maximum
        cast(c,2044,v.role);c.drain(1.1);cast(c,2057,c.role);c.drain(.25)
        mark=len(c.received);cast(c,2041,v.role);c.drain(1);v.drain(.1)
        r['hits']=hits(c.received[mark:])
        assert {2041,20571,20572}<={h['spell'] for h in r['hits'] if h['caster']==c.role and h['target']==v.role},'Burst did not exercise multiple real attacks'
        effects=[struct.unpack_from('<i',p,6)[0] for k,p in c.received[mark:] if k==104 and struct.unpack_from('<I',p,2)[0]==c.role and struct.unpack_from('<i',p,6)[0]>0]
        r['healing_effects']=effects;r['hp_before']=before;r['hp_after'],r['max_hp']=hp(c)
        assert len(effects)==1 and effects[0]>0,('Spirit Drain1s gate missing or healing absent',effects)
        assert r['hp_after']>before,'Healing effect did not restore actual HP'
        r['errors']=c.errors+v.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc())
    finally:
        for who in (v,c):
            if who:who.close()
        secrets.token_hex=original
        out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

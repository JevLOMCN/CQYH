"""Natural 1430 strike prepares and consumes real next-strike enhancement."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory,wait_for_private_players
from probe_archer_reactive import cast,auras,hits
from probe_archer_mines import jump
from probe_rogue_core import attributes,removed

def main():
    out=Path(sys.argv[1]);c=v=None;actors=[];r={'success':False,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        for level in (60,59):
            a=Tracked(0);actors.append(a);gm(a,f'level {level}');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3');gm(a,'additem 99900002 1')
            w=next(i for i in inventory(a.received) if i['template']==99900002 and i['container']!=0)
            a.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert a.wait(129)
        c,v=actors;r['roles']=[c.role,v.role];gm(c,'learnspell 1132 3')
        jump(c,29328,16688);jump(v,29328,16656);c.drain(9);v.drain(.1);wait_for_private_players(actors)
        base=attributes(c.received);at=len(c.received);attempts=[];state=None
        for serial in range(1,31):
            shot=len(c.received);cast(c,1030,v.role,serial);c.drain(1.2);v.drain(.05)
            attempts += [h for h in hits(c.received[shot:]) if h['caster']==c.role and h['target']==v.role]
            state=next((a for a in auras(c.received[shot:],c.role) if a['aura']==11320),None)
            if state:break
        r['attempts']=attempts;assert state,'Natural Slaying1430 did not prepare enhanced next strike'
        assert any(h['spell']==1430 and h['delta']<0 for h in attempts),'No actual Slaying damage caused preparation'
        r['state']=state;r['base_accuracy']=base[20];r['boost_accuracy']=attributes(c.received)[20]
        assert r['boost_accuracy']==base[20]+3,'Rank3 enhanced accuracy missing'
        shot=len(c.received);cast(c,1030,v.role,100);c.drain(1.3);v.drain(.05)
        r['next_hits']=[h for h in hits(c.received[shot:]) if h['caster']==c.role and h['target']==v.role]
        assert r['next_hits'] and any(h['delta']<=-50 for h in r['next_hits']),'Enhanced next strike did not cause actual extra damage'
        assert removed(c.received[shot:],c.role,state['instance']),'Next strike did not consume enhancement'
        assert not any(a['aura']==11320 for a in auras(c.received[shot:],c.role)),'Enhancement retriggered inside real cooldown'
        assert attributes(c.received)[20]==base[20],'Consumed accuracy did not roll back'
        r['errors']=[e for a in actors for e in a.errors];assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=[e for a in actors for e in a.errors])
    finally:
        for a in reversed(actors):a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

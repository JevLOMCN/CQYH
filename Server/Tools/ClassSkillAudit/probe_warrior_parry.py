"""Warrior field/dash stay outside reference parryable-sword classification."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory,wait_for_private_players
from probe_archer_reactive import cast,hits,auras
from probe_archer_mines import jump
from probe_rogue_core import attributes

def main():
    out=Path(sys.argv[1]);mode=sys.argv[2];actors=[];r={'success':False,'mode':mode,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        for cls,level,item in ((5,59,99900100),(0,60,99900002)):
            a=Tracked(cls);actors.append(a);gm(a,f'level {level}');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3')
            if cls==0:gm(a,f'additem {item} 1')
            w=next(i for i in inventory(a.received) if i['template']==item and i['container']!=0)
            a.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert a.wait(129)
        c,v=actors;r['roles']=[c.role,v.role];jump(c,29328,16688);jump(v,29328,16656);c.drain(9);v.drain(.1);wait_for_private_players(actors)
        gm(c,'equiprune 1213 0');at=len(c.received);cast(c,1213,c.role);c.drain(.7)
        assert any(a['aura']==12130 for a in auras(c.received[at:],c.role)),'Actual parry stance absent'
        skill=1049 if mode=='field' else 1050;gm(v,f'equiprune {skill} 0');v.game.send(struct.pack('<HH',33,skill));v.drain(.5)
        a=attributes(v.received);b=attributes(c.received);at=len(v.received);cast(v,1030,c.role);v.drain(7 if mode=='field' else 2);c.drain(.1)
        spell=10490 if mode=='field' else 1450
        r['hits']=[h for h in hits(v.received[at:]) if h['caster']==v.role and h['target']==c.role and h['spell']==spell and h['delta']<0]
        r['minimum']=40+a[6]*3500//10000-b[3] if mode=='field' else 50+a[6]*18000//10000-b[3]
        assert r['hits'],'Actual non-parryable Warrior attack did not hit'
        assert all(-h['delta']>=r['minimum'] for h in r['hits']),'Field/dash was incorrectly reduced by adjacent parry'
        r['errors']=[e for actor in actors for e in actor.errors];assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=[e for a in actors for e in a.errors])
    finally:
        for a in reversed(actors):a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

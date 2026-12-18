"""Natural Heavenly shield-break chance and shield-family exclusion."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory,wait_for_private_players
from probe_archer_reactive import cast,auras,hits
from probe_archer_mines import jump
from probe_rogue_core import removed,attributes

def main():
    out=Path(sys.argv[1]);mode=sys.argv[2];actors=[];r={'success':False,'mode':mode,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        for cls,level,item in ((0,60,99900002),(5,59,99900100)):
            a=Tracked(cls);actors.append(a);gm(a,f'level {level}');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3')
            if cls==0:gm(a,f'additem {item} 1')
            w=next(i for i in inventory(a.received) if i['template']==item and i['container']!=0)
            a.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert a.wait(129)
        c,v=actors;r['roles']=[c.role,v.role];jump(c,29328,16688);jump(v,29328,16656);c.drain(9);v.drain(.1);wait_for_private_players(actors)
        rune=2 if mode=='break' else 1;gm(c,f'equiprune 1050 {rune}');gm(v,'equiprune 1213 0');r['attempts']=[];broken=False
        for attempt in range(6 if mode=='break' else 1):
            if attempt:c.drain(31);v.drain(.1)
            mark=len(c.received);cast(v,1213,v.role,attempt+1);v.drain(.7);c.drain(.1)
            state=next((a for a in auras(c.received[mark:],v.role) if a['aura']==12130),None);assert state,'Actual physical shield unavailable'
            c.game.send(struct.pack('<HH',33,1050));c.drain(.5);shot=len(c.received)
            for n in range(3):
                cast(c,1030,v.role,20+attempt*3+n);c.drain(1.2);v.drain(.05)
                actual=[h for h in hits(c.received[shot:]) if h['caster']==c.role and h['target']==v.role and h['spell']==1450 and h['delta']<0]
                if actual:break
            assert actual,'Heavenly prepared root failed actual hit'
            broken=removed(c.received[shot:],v.role,state['instance'])
            r['attempts'].append({'hit':actual,'shield':state,'broken':broken})
            if mode=='exclude':
                assert not broken,'Magic-only inscription broke a physical shield';break
            if broken:break
        if mode=='break':assert broken,'Natural physical shield-break never occurred in six ordinary cooldown casts'
        r['errors']=[e for a in actors for e in a.errors];assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=[e for a in actors for e in a.errors])
    finally:
        for a in reversed(actors):a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

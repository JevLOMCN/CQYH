"""Normal probability Poison effects; no GM damage or forced proc flags."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory,spawn_owned_npc
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits

def ticks(events,aid,owner,target):
    return [struct.unpack_from('<i',p,16)[0] for k,p in events if k==119 and struct.unpack_from('<HII',p,6)==(aid,owner,target)]

def main():
    out=Path(sys.argv[1]);rune=int(sys.argv[2]);c=v=None;fixtures=set();r={'success':False,'rune':rune,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex
    secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(2);r['rogue']=c.role;gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp');gm(c,'pk 3')
        weapon=next(i for i in inventory(c.received) if i['template']==89900002)
        c.game.send(struct.pack('<HBBBB',44,weapon['container'],weapon['slot'],0,0));assert c.wait(129)
        gm(c,f'equiprune 1533 {rune}')
        if rune==0:
            at=len(c.received);gm(c,'jump sncs1')
            assert any(k==41 for k,p in c.received[at:]) or c.wait(41)
            c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5)
        else:
            v=Tracked(0);r['victim']=v.role;gm(v,'level 59');gm(v,'fullhp');gm(v,'pk 3')
            jump(c,29328,16688);jump(v,29328,16656);c.drain(9);v.drain(.1)
        assert not {o for who in (c,v) if who for o in who.actors if o>>28==0}-{c.role, v.role if v else c.role},'Foreign role'
        at=len(c.received);cast(c,1533,c.role);c.drain(.5)
        coat=next(a for a in auras(c.received[at:],c.role) if a['aura']==(15330,15332,15334,15335,15338,15300)[rune])
        r['coating']=coat;assert coat['duration']==1800000
        r['attempts']=[]
        for n in range(40):
            if rune==0:
                target=spawn_owned_npc(c,5218);fixtures.add(target)
            else:target=v.role
            at=len(c.received);cast(c,1530,target,(n+2)&255);c.drain(1.6)
            if v:v.drain(.05)
            states=auras(c.received[at:],target);found=[a for a in states if a['aura']==(15304 if rune==0 else 15333 if rune==1 else 15339)]
            r['attempts'].append({'target':target,'states':states,'hits':hits(c.received[at:])})
            if found:
                c.drain(5 if rune!=4 else 7)
                if v:v.drain(.1)
                expected=15304 if rune==0 else 15339
                if rune!=1:
                    r['ticks']=ticks(c.received[at:],expected,c.role,target)
                    assert sum(t<0 for t in r['ticks'])>=2,('No periodic actual poison HP loss',r['ticks'])
                else:
                    changes=[struct.unpack_from('<i',p,3)[0] for k,p in v.received if k==77 and p[2]==21]
                    r['agility_changes']=changes
                    assert len(changes)>=3 and min(changes)<changes[0] and changes[-1]==changes[0],'Eagle agility did not apply and rollback'
                break
            if rune==0:
                if target not in c.dead:gm(c,f'kill {target}')
                fixtures.discard(target)
        else:raise AssertionError('No Poison proc after40normal attacks at native probability')
        r['errors']=c.errors+(v.errors if v else []);assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc())
    finally:
        if c:
            for target in fixtures:
                if target not in c.dead:gm(c,f'kill {target}')
        for who in (v,c):
            if who:who.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({k:v for k,v in r.items() if k!='attempts'},ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

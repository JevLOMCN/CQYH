"""Real shadow guard template, damage transfer, stationary range and expiry."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import removed,point_cast

def hp(events,role):
    return next(struct.unpack_from('<ii',p,6) for k,p in reversed(events) if k==78 and struct.unpack_from('<I',p,2)[0]==role)

def main():
    out=Path(sys.argv[1]);rune=int(sys.argv[2]);c=v=None;r={'success':False,'rune':rune,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex
    secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(2);v=Tracked(6);r.update(rogue=c.role,attacker=v.role)
        for who,level,item in ((c,60,89900002),(v,59,99900199)):
            gm(who,f'level {level}');gm(who,'fullhp');gm(who,'fullmp');gm(who,'pk 3')
            weapon=next(i for i in inventory(who.received) if i['template']==item)
            who.game.send(struct.pack('<HBBBB',44,weapon['container'],weapon['slot'],0,0));assert who.wait(129)
        gm(c,f'equiprune 1546 {rune}');jump(c,29328,16688);jump(v,29392,16688);c.drain(9);v.drain(.1)
        assert not {o for who in (c,v) for o in who.actors if o>>28==0}-{c.role,v.role},'Foreign role'
        before=set(c.npcs);at=len(c.received);point_cast(c,1546,c.position[0],c.position[1]-32);c.drain(2);v.drain(.1)
        expected=(2491,2492,2494,2493)[rune]
        guards=[oid for oid,npc in c.npcs.items() if oid not in before and npc.get('template')==expected]
        r['cast_errors']=c.errors;r['cast_packets']=[{'id':k,'hex':p.hex()} for k,p in c.received[at:] if k in (60,65,66,93,94,95,98,99,108)]
        assert len(guards)==1,('No exact Shadow Guard template',expected,guards)
        guard=guards[0];r.update(guard=guard,template=expected,position=c.actors.get(guard))
        owner_state=next(a for a in auras(c.received[at:],c.role) if a['aura']==15460+rune)
        assert owner_state['caster']==guard,'Guard owner state has incorrect source'
        r['owner_state']=owner_state
        initial,maxhp=hp(c.received,guard);r['initial_guard_hp']=[initial,maxhp]
        if len(sys.argv)>3:
            mode=sys.argv[3]
            if mode=='map':
                gm(c,'jump sncs1');c.game.send(struct.pack('<HH',642,0));assert c.wait(39)
            elif mode=='logout':
                c.game.s.close();c.game=None
            else:raise AssertionError('Unknown cleanup mode')
            v.drain(2)
            r['cleanup']=mode;r['observer_guard_present']=guard in v.actors
            assert guard not in v.actors,'Shadow guard leaked after owner map/logout'
            assert not v.errors,v.errors
            r['success']=True
            return 0
        at_hit=len(c.received);cast(v,3201,c.role);v.drain(1.2);c.drain(.2)
        r['owner_hits']=[h for h in hits(c.received[at_hit:]) if h['caster']==v.role and h['target']==c.role and h['delta']<0]
        current,_=hp(c.received,guard);r['guard_hp_after_share']=current
        assert r['owner_hits'] and current<initial,'No actual damage transfer'
        assert c.actors.get(guard)==r['position'],'Stationary guard moved'
        # Seven-grid separation is outside ordinary4, inside Dark's current8.
        jump(c,29328,16880);jump(v,29392,16880);c.drain(.2)
        at_far=len(c.received);cast(v,3201,c.role,4);v.drain(1.2);c.drain(.2)
        after,_=hp(c.received,guard);r['far_guard_hp']=after
        assert any(h['caster']==v.role and h['target']==c.role and h['delta']<0 for h in hits(c.received[at_far:])),'Far fixture attack did not land'
        if rune==3:assert after<current,'Dark enlarged range failed'
        else:assert after==current,'Guard shared outside4-grid range'
        c.drain(owner_state['duration']/1000+.8);v.drain(.1)
        assert guard not in c.actors,'Guard did not naturally disappear'
        assert removed(c.received,c.role,owner_state['instance']),'Owner guard state leaked after expiry'
        r['errors']=c.errors+v.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc())
    finally:
        for who in (v,c):
            if who:who.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

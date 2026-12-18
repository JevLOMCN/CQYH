"""Actual collision-aware charge and ordinary-NPC roar, owned fixtures only."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory,spawn_owned_npc,wait_for_private_players
from probe_archer_reactive import cast,auras,hits
from probe_archer_mines import jump
from probe_rogue_core import point_cast,attributes,removed

def main():
    out=Path(sys.argv[1]);mode=sys.argv[2];rune=int(sys.argv[3]) if len(sys.argv)>3 else 0
    actors=[];fixtures=set();c=None;r={'success':False,'mode':mode,'rune':rune,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(0);actors.append(c);r['role']=c.role
        gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp');gm(c,'additem 99900002 1')
        w=next(i for i in inventory(c.received) if i['template']==99900002 and i['container']!=0)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        if mode=='roar':
            gm(c,'jump sncs1');c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5)
            wait_for_private_players(actors)
            target=spawn_owned_npc(c,949);fixtures.add(target)
            if rune:gm(c,f'equiprune 1037 {rune}')
            at=len(c.received);cast(c,1037,c.role);c.drain(2)
            states=auras(c.received[at:],target);r['states']=states
            assert any(s['aura']==10370 for s in states),'Roar did not stun an ordinary lower-level NPC'
            r['hits']=hits(c.received[at:])
            assert not any(h['caster']==c.role and h['delta']<0 for h in r['hits']),'Utility roar unexpectedly dealt damage'
            c.drain(5.5)
            state=next(s for s in states if s['aura']==10370)
            assert any(k==117 and struct.unpack_from('<I',p,2)[0]==target and struct.unpack_from('<I',p,6)[0]==state['instance'] for k,p in c.received[at:]),'Roar control did not expire'
        else:
            if mode=='enhanced-charge':gm(c,'learnspell 1135 3')
            v=Tracked(0);actors.append(v);gm(v,'level 59');gm(v,'fullhp');gm(v,'pk 3');gm(c,'pk 3')
            jump(c,29328,16688);jump(v,29328,16656);c.drain(9);v.drain(.1);wait_for_private_players(actors)
            if rune:gm(c,f'equiprune 1035 {rune}')
            start=c.position;other=v.position;at=len(c.received);base=attributes(c.received)
            cast(c,1035,v.role);c.drain(3);v.drain(.1)
            r.update(start=start,end=c.position,target_start=other,target_end=v.position,states=auras(c.received[at:],v.role))
            assert c.position!=start,'Savage charge did not move caster'
            assert v.position!=other,'Savage charge did not push the lower-level target'
            assert max(abs(c.position[i]-start[i]) for i in (0,1))<=160,'Charge exceeded native channel path'
            if mode=='enhanced-charge':
                state=next((a for a in auras(c.received[at:],c.role) if a['aura']==11350),None)
                assert state,'Successful charge did not prepare enhanced speed'
                r.update(enhanced_state=state,speed_before=base[19],speed_during=attributes(c.received)[19])
                assert attributes(c.received)[19]<base[19],'Enhanced charge did not accelerate movement'
                r['extra_hits']=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['target']==v.role and h['spell']==11350 and h['delta']<0]
                assert len(r['extra_hits'])==1,'Enhanced charge did not respect actual extra hit/cooldown'
                c.drain(4);assert removed(c.received[at:],c.role,state['instance']),'Enhanced charge speed did not expire'
                r['speed_after']=attributes(c.received)[19]
                assert attributes(c.received)[19]==base[19],'Enhanced charge speed failed to roll back'
        c.game.send(struct.pack('<HI',1007,0x5891));assert c.wait(1010),'Utility cast disconnected player'
        r['errors']=[e for a in actors for e in a.errors];assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=[e for a in actors for e in a.errors])
    finally:
        if c:
            for obj in fixtures:
                if obj not in c.dead:
                    try:gm(c,f'kill {obj}')
                    except Exception:pass
        for a in reversed(actors):a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

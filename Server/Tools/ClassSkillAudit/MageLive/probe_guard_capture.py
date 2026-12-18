"""Normal capture/follow/AI and exact-target rejection on owned fixtures."""
from pathlib import Path
import argparse,json,secrets,struct,sys,time,traceback
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent));sys.path.insert(0,str(HERE.parent/'Taoist'))
from live_helpers import Checked,learn_owned
from probe_skills import gm,inventory,spawn_owned_npc,wait_for_private_players
from probe_archer_reactive import cast,hits
from probe_archer_mines import jump
from fixtures import combat_landing

def main():
    p=argparse.ArgumentParser();p.add_argument('output',type=Path);p.add_argument('skill',type=int,choices=(2555,2556));p.add_argument('--window-confirmed',action='store_true');a=p.parse_args()
    assert a.window_confirmed,'Requires assigned shared WS window'
    r={'success':False,'skill':a.skill,'owned_roles_only':True,'gui_verified':False};c=None;fixtures=set()
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        from fixtures import runtime_stamp
        r.update(runtime_stamp())
        c=Checked(1);r['role']=c.role;assert c.role!=192
        gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp');gm(c,'god 1')
        gm(c,'additem 99900003 1')
        w=next(i for i in inventory(c.received) if i['template']==99900003 and i['container']!=0)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        gm(c,'jump sncs1');c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5);wait_for_private_players((c,))
        landing,terrain=combat_landing(c);r['combat_floor']=terrain;jump(c,*landing);c.drain(.5)
        learn_owned(c,a.skill,0);r['book']=c.book[a.skill].copy()
        # Wrong ordinary monster must remain wild and alive; no client fake pet.
        wrong=spawn_owned_npc(c,951);fixtures.add(wrong);at=len(c.received);errors=len(c.errors)
        cast(c,a.skill,wrong);c.drain(2)
        r['wrong_target_errors']=c.errors[errors:]
        assert r['wrong_target_errors'],'Wrong target was silently accepted'
        assert wrong not in c.dead and c.npcs[wrong].get('host',0)==0,'Ordinary NPC was consumed or converted'
        assert not any(k==66 and struct.unpack_from('<I',b,18)[0]==c.role for k,b in c.received[at:] if len(b)==58),'Wrong target generated a pet'
        gm(c,f'kill {wrong}');fixtures.discard(wrong)
        template=1191 if a.skill==2555 else 1192
        wild=spawn_owned_npc(c,template);fixtures.add(wild);c.drain(2)
        before=set(c.npcs);at=len(c.received);errors=len(c.errors);cast(c,a.skill,wild,2);c.drain(2.5)
        pets={o for o,n in c.npcs.items() if o not in before and n.get('template')==template and n.get('host')==c.role and o in c.actors and o not in c.dead}
        r['capture_notifications']=c.errors[errors:]
        r['capture_errors']=[e for e in c.errors[errors:] if e!='Game returned error 9473']
        r['spawn_packets']=[b.hex() for k,b in c.received[at:] if k==66]
        assert len(pets)==1 and not r['capture_errors'],('Exact owner-bearing pet missing',pets,r['capture_errors'])
        pet=next(iter(pets));r['pet']=pet;fixtures.add(pet)
        assert wild in c.dead or wild not in c.actors,'Captured wild source remains active'
        start=c.actors[pet];owner_start=c.position
        for _ in range(6):
            x,y=c.position;c.game.send(struct.pack('<HHH',17,y,x-64));c.drain(1.3)
        deadline=time.monotonic()+12
        while time.monotonic()<deadline and pet in c.actors and max(abs(c.actors[pet][i]-c.position[i]) for i in (0,1))>96:c.drain(.5)
        r['follow']={'owner_start':owner_start,'owner_end':c.position,'pet_start':start,'pet_end':c.actors.get(pet)}
        assert c.position!=owner_start and c.actors.get(pet)!=start,'Normal owner/pet movement did not occur'
        assert pet in c.actors and max(abs(c.actors[pet][i]-c.position[i]) for i in (0,1))<=96,'Pet failed to follow'
        jump(c,*landing);c.drain(3)
        learn_owned(c,2531,0)
        enemy=spawn_owned_npc(c,951);fixtures.add(enemy);at=len(c.received);deadline=time.monotonic()+24
        cast(c,2531,enemy,3)
        while time.monotonic()<deadline:
            c.drain(1)
            r['combat_hits']=hits(c.received[at:])
            r['combat_positions']={'owner':c.position,'pet':c.actors.get(pet),'target':c.actors.get(enemy)}
            r['pet_cast_packets']=[b.hex() for k,b in c.received[at:] if k in (94,95,96) and struct.unpack_from('<I',b,2)[0]==pet]
            actual=[h for h in r['combat_hits'] if h['caster']==pet and h['target']==enemy and h['delta']<0]
            if actual:break
            assert enemy not in c.dead,'Fixture died before the captured pet attacked'
        r['pet_hits']=actual;assert actual,'Captured guard produced no real AI damage'
        c.game.send(struct.pack('<HI',1007,0x5811));assert c.wait(1010)
        r['success']=True
    except Exception as e:r.update(error=str(e),traceback=traceback.format_exc(),errors=c.errors if c else [])
    finally:
        if c:
            for obj in fixtures:
                if obj not in c.dead:
                    try:gm(c,f'kill {obj}')
                    except Exception:pass
            c.close()
        secrets.token_hex=original;a.output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf8')
    print(json.dumps(r));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

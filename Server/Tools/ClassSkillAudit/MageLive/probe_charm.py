"""Charm via ordinary probabilistic casts, then AI/follow/save restoration."""
from pathlib import Path
import argparse,json,secrets,struct,sys,time,traceback
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent));sys.path.insert(0,str(HERE.parent/'Taoist'))
from live_helpers import Checked,learn_owned
from probe_skills import gm,inventory,spawn_owned_npc,wait_for_private_players
from probe_archer_reactive import cast,hits
from fixtures import runtime_stamp,combat_landing
from probe_archer_mines import jump

def main():
    p=argparse.ArgumentParser();p.add_argument('output',type=Path);p.add_argument('--window-confirmed',action='store_true');a=p.parse_args();assert a.window_confirmed
    r=dict(success=False,owned_roles_only=True,gui_verified=False,probability_quantified=False,attempts=[]);c=None;fixtures=set()
    old=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else old(n)
    try:
        r['reference_capture_fixture']={'template':823,'reference_can_charm':True,'reference_base_probability':0.2,'native_species':10,'native_attack':3775}
        r.update(runtime_stamp());c=Checked(1);r['role']=c.role;assert c.role!=192
        gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp');gm(c,'additem 99900003 1')
        w=next(i for i in inventory(c.received) if i['template']==99900003 and i['container']!=0);c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        gm(c,'jump sncs1');c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5);wait_for_private_players((c,))
        landing,terrain=combat_landing(c);r['combat_floor']=terrain;jump(c,*landing);c.drain(.5)
        learn_owned(c,2541,0);learn_owned(c,2531,0)
        wild=spawn_owned_npc(c,823);fixtures.add(wild);pet=None
        for serial in range(1,41):
            gm(c,'fullhp');gm(c,'fullmp');at=len(c.received);errors=len(c.errors);before=set(c.npcs)
            cast(c,2541,wild,serial);c.drain(3)
            pets=[o for o,n in c.npcs.items() if o not in before and n.get('template')==823 and n.get('host')==c.role and o in c.actors and o not in c.dead]
            r['attempts'].append(dict(index=serial,errors=c.errors[errors:],hits=hits(c.received[at:]),pets=pets))
            if pets:assert len(pets)==1;pet=pets[0];break
            assert wild not in c.dead,'Normal Charm killed wild target instead of attempting capture'
        assert pet,'No normal charm conversion after bounded natural attempts';fixtures.add(pet);r['pet']=pet
        assert wild in c.dead or wild not in c.actors,'Wild source left active after conversion'
        enemy=spawn_owned_npc(c,931);fixtures.add(enemy);at=len(c.received);cast(c,2531,enemy,50)
        deadline=time.monotonic()+25
        while time.monotonic()<deadline:
            c.drain(.5);actual=[h for h in hits(c.received[at:]) if h['caster']==pet and h['target']==enemy and h['delta']<0]
            if actual:break
        r['pet_hits']=actual;assert actual,'Charmed pet never inflicted actual damage'
        gm(c,f'kill {enemy}');fixtures.discard(enemy)
        scene_before=c.scene;gm(c,'additem 80202 1');stone=next(i for i in inventory(c.received) if i['template']==80202)
        c.game.send(struct.pack('<HBB',45,stone['container'],stone['slot']));assert c.wait(41,seconds=15)
        c.actors.clear();c.npcs.clear();c.dead.clear();c.game.send(struct.pack('<HH',642,0));assert c.wait(39,seconds=15);c.drain(2)
        mapped=[o for o,n in c.npcs.items() if n.get('template')==823 and n.get('host')==c.role and o in c.actors and o not in c.dead]
        r['normal_map_change']=dict(before=scene_before,after=c.scene,pets=mapped);assert c.scene!=scene_before and len(mapped)==1,'Charmed pet failed normal return-stone following'
        fixtures=set(mapped)
        c.received.clear();c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,seconds=20);assert c.wait(1004)
        c.actors.clear();c.npcs.clear();c.dead.clear();c.received.clear();c.errors.clear();c.enter();c.drain(1)
        restored=[o for o,n in c.npcs.items() if n.get('template')==823 and n.get('host')==c.role and o in c.actors and o not in c.dead]
        r['restored_pets']=restored;assert not restored,'Existing zero-offline-grace policy failed to clear pet'
        r['logout_policy']='Native zero offline grace/reference pets do not survive logout; skillbook must persist'
        fixtures=set(restored);r['saved_book']=dict(c.book.get(2541,{}));assert 2541 in c.book
        c.game.send(struct.pack('<HI',1007,0x5822));assert c.wait(1010);r['success']=True
    except Exception as e:r.update(error=str(e),traceback=traceback.format_exc(),errors=c.errors if c else [])
    finally:
        if c:
            for o in fixtures:
                if o not in c.dead:
                    try:gm(c,f'kill {o}')
                    except Exception:pass
            c.close()
        secrets.token_hex=old;a.output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf8')
    print(json.dumps(r));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

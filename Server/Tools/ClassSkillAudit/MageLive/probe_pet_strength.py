"""Natural pet attacks at1/3/2 pets plus normal full-capacity rejection."""
from pathlib import Path
import argparse,json,secrets,struct,sys,time,traceback
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent));sys.path.insert(0,str(HERE.parent/'Taoist'))
from live_helpers import Checked,learn_owned
from probe_skills import gm,inventory,spawn_owned_npc,wait_for_private_players
from probe_archer_reactive import cast,hits
from probe_archer_mines import jump
from fixtures import runtime_stamp,combat_landing

def owned(c):return {o for o,n in c.npcs.items() if n.get('host')==c.role and o in c.actors and o not in c.dead}
def mp(c):return [struct.unpack_from('<i',b,2)[0] for k,b in c.received if k==79 and len(b)==6][-1]

def main():
    p=argparse.ArgumentParser();p.add_argument('output',type=Path);p.add_argument('--window-confirmed',action='store_true');a=p.parse_args();assert a.window_confirmed
    r=dict(success=False,owned_roles_only=True,gui_verified=False,gm_pet_removal_fixture=True,samples={});c=None;fixtures=set()
    old=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else old(n)
    try:
        r.update(runtime_stamp());c=Checked(1);r['role']=c.role;assert c.role!=192
        gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp');gm(c,'additem 99900003 1')
        w=next(i for i in inventory(c.received) if i['template']==99900003 and i['container']!=0);c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        gm(c,'jump sncs1');c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5);wait_for_private_players((c,))
        landing,terrain=combat_landing(c);r['combat_floor']=terrain;jump(c,*landing);c.drain(.5)
        for skill in (2555,2741,2531):learn_owned(c,skill,0)
        if 2558 in c.book:gm(c,'forgetspell 2558')
        serial=0
        def capture():
            nonlocal serial
            gm(c,'fullhp');gm(c,'fullmp');before=owned(c);wild=spawn_owned_npc(c,1191);fixtures.add(wild);serial+=1
            cast(c,2555,wild,serial);c.drain(3)
            fresh=owned(c)-before;assert len(fresh)==1,('Normal capture failed',fresh,c.errors);pet=next(iter(fresh));fixtures.add(pet);return pet
        first=capture();r['first_pet']=first
        for label,wanted in (('one',1),('three',3),('two',2)):
            while len(owned(c))<wanted:capture()
            if len(owned(c))>wanted:
                other=next(o for o in owned(c) if o!=first);gm(c,f'kill {other}');fixtures.discard(other);c.drain(.5)
            assert len(owned(c))==wanted
            gm(c,'fullhp');gm(c,'fullmp');target=spawn_owned_npc(c,1011);fixtures.add(target);at=len(c.received);serial+=1;cast(c,2531,target,serial)
            deadline=time.monotonic()+18
            while time.monotonic()<deadline:
                c.drain(.5);actual=[h for h in hits(c.received[at:]) if h['caster']==first and h['target']==target and h['delta']<0]
                if len(actual)>=2:break
                assert target not in c.dead,'Target died before the observed pet sample'
            r['samples'][label]=dict(pets=sorted(owned(c)),hits=actual);assert actual,('No natural pet damage',label)
            gm(c,f'kill {target}');fixtures.discard(target);c.drain(1)
        values={key:[-h['delta'] for h in value['hits']] for key,value in r['samples'].items()};r['actual_damage']=values
        assert min(values['three'])>max(values['one']),'Learned2741 did not increase real attacking-pet damage'
        assert max(values['two'])<min(values['three']),'2741 bonus remained below3 pets'
        while len(owned(c))<6:capture()
        r['native_capacity']=6
        wild=spawn_owned_npc(c,1191);fixtures.add(wild);gm(c,'fullmp');before_mp=mp(c);before=owned(c);errors=len(c.errors);serial+=1
        cast(c,2555,wild,serial);c.drain(1)
        r['cap']=dict(before=sorted(before),after=sorted(owned(c)),mp_before=before_mp,mp_after=mp(c),errors=c.errors[errors:])
        assert c.errors[errors:]==['Game returned error 1294'] and owned(c)==before and mp(c)==before_mp,'Full capacity consumed resources or created a pet'
        assert wild not in c.dead and c.npcs[wild].get('host',0)==0,'Rejected wild guard was consumed'
        gm(c,f'kill {wild}');fixtures.discard(wild)
        scene_before=c.scene;gm(c,'additem 80202 1');stone=next(i for i in inventory(c.received) if i['template']==80202)
        c.game.send(struct.pack('<HBB',45,stone['container'],stone['slot']));assert c.wait(41,seconds=15)
        c.actors.clear();c.npcs.clear();c.dead.clear();c.game.send(struct.pack('<HH',642,0));assert c.wait(39,seconds=15);c.drain(2)
        mapped=owned(c);r['normal_map_change']=dict(before=scene_before,after=c.scene,pets=sorted(mapped));assert c.scene!=scene_before and len(mapped)==6,'Guards failed normal return-stone following'
        fixtures=set(mapped)
        c.received.clear();c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,seconds=20);assert c.wait(1004)
        c.actors.clear();c.npcs.clear();c.dead.clear();c.received.clear();c.errors.clear();c.enter();c.drain(1)
        r['saved_book']=dict(c.book.get(2741,{}));r['logout_pets']=sorted(owned(c));assert not owned(c) and 2741 in c.book,'Guard logout policy or learned passive save failed'
        fixtures=set()
        c.game.send(struct.pack('<HI',1007,0x5824));assert c.wait(1010);r['success']=True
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

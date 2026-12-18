"""Owned normal Mage control requests, no forced effects or probability edits."""
from pathlib import Path
import argparse,json,secrets,struct,sys,time,traceback
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent));sys.path.insert(0,str(HERE.parent/'Taoist'))
from live_helpers import Checked,learn_owned
from probe_skills import gm,inventory,spawn_owned_npc,wait_for_private_players
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import point_cast,attributes
from probe_archer_mines import jump
from fixtures import combat_landing

def main():
    p=argparse.ArgumentParser();p.add_argument('output',type=Path);p.add_argument('skill',type=int,choices=(2532,2535,2538,2547,2738));p.add_argument('--window-confirmed',action='store_true');a=p.parse_args();assert a.window_confirmed
    r=dict(success=False,skill=a.skill,owned_roles_only=True,gui_verified=False);c=None;fixtures=set()
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        from fixtures import runtime_stamp
        r.update(runtime_stamp())
        c=Checked(1);r['role']=c.role;assert c.role!=192
        gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp');gm(c,'god 1')
        gm(c,'additem 99900003 1');w=next(i for i in inventory(c.received) if i['template']==99900003 and i['container']!=0)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        gm(c,'jump sncs1');c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5);wait_for_private_players((c,))
        landing,terrain=combat_landing(c);r['combat_floor']=terrain;jump(c,*landing);c.drain(.5)
        learn_owned(c,a.skill,0)
        if a.skill==2532:
            target=spawn_owned_npc(c,951);fixtures.add(target);tx,ty=c.actors[target];jump(c,tx,ty-32);c.drain(.5);start=c.actors[target];at=len(c.received);errors=len(c.errors)
            cast(c,2532,c.role);c.drain(2)
            r.update(target=target,before=start,after=c.actors.get(target),hits=hits(c.received[at:]),errors=c.errors[errors:])
            assert not r['errors'] and r['after'] and r['after']!=start,'No authoritative repel movement'
        elif a.skill==2535:
            at=len(c.received);errors=len(c.errors);cast(c,2535,c.role);c.drain(1)
            r['states']=auras(c.received[at:],c.role);assert not c.errors[errors:]
            state=next(s for s in r['states'] if s['aura']==25350);r['duration']=state['duration'];r['damage_reduction_verified']=False
            c.drain(state['duration']/1000+2)
            assert any(k==117 and len(b)==10 and struct.unpack_from('<II',b,2)==(c.role,state['instance']) for k,b in c.received[at:]),'Shield failed natural removal'
        elif a.skill==2538:
            start=(c.scene,c.position);r['attempts']=[]
            for serial in range(1,21):
                at=len(c.received);errors=len(c.errors);cast(c,2538,c.role,serial);c.drain(2.8)
                r['attempts'].append(dict(errors=c.errors[errors:],scene=c.scene,position=c.position))
                if any(k==41 for k,b in c.received[at:]):
                    c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5)
                if (c.scene,c.position)!=start:break
            r.update(before=start,after=(c.scene,c.position));assert r['after']!=start,'No normal random teleport after bounded natural attempts'
        elif a.skill==2547:
            target=spawn_owned_npc(c,9264);fixtures.add(target);r['target']=target;r['attempts']=[]
            for serial in range(1,21):
                gm(c,'fullmp');at=len(c.received);errors=len(c.errors);cast(c,2547,target,serial);c.drain(3.5)
                r['attempts'].append(dict(errors=c.errors[errors:],hits=hits(c.received[at:]),dead=target in c.dead))
                if target in c.dead:break
            assert target in c.dead,'No normal Holy Word kill after bounded natural attempts'
            r['natural_kill']=True;r['probability_quantified']=False
        else:
            learn_owned(c,2531,0);baseline=attributes(c.received);r['attempts']=[];found=None
            for serial in range(1,41):
                gm(c,'fullhp');gm(c,'fullmp')
                target=spawn_owned_npc(c,951);fixtures.add(target);at=len(c.received);errors=len(c.errors);cast(c,2531,target,serial);c.drain(2.5)
                assert not c.errors[errors:],c.errors[errors:]
                states=auras(c.received[at:],c.role);r['attempts'].append(dict(errors=c.errors[errors:],states=states,hits=hits(c.received[at:])))
                found=next((s for s in states if s['aura']==27380),None)
                if found:break
                gm(c,f'kill {target}');fixtures.discard(target)
            assert found,'No natural learned passive proc in bounded sample'
            r['proc']=found;r['baseline']=baseline;r['active']=attributes(c.received)
            assert all(r['active'][k]<baseline[k] for k in (18,19)) and all(r['active'][k]>baseline[k] for k in (21,22)),'Natural passive state had no real speed/agility/dodge effect'
            c.drain(found['duration']/1000+2);r['expired']=attributes(c.received)
            assert all(r['expired'].get(k,v)==v for k,v in baseline.items() if k in (18,19,21,22)),'Passive attributes failed natural rollback'
            r['probability_quantified']=False
        c.game.send(struct.pack('<HI',1007,0x5820));assert c.wait(1010);r['success']=True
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

"""Real native saved-pet3019 acceptance; no network until assigned window."""
from pathlib import Path
import argparse,json,secrets,struct,sys,time,traceback
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from probe_skills import gm,inventory,spawn_owned_npc,wait_for_private_players
from live_helpers import Checked as Tracked,learn_owned,learn_book_owned
from probe_archer_reactive import cast,hits
from probe_rogue_core import point_cast
from probe_core import equip,material,mp
def pets(c):return {o for o,n in c.npcs.items() if n.get('template')==9291 and o in c.actors and o not in c.dead}
def enter_private(c):
    at=len(c.received);gm(c,'jump sncs1');assert any(k==41 for k,p in c.received[at:]) or c.wait(41)
    c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5);assert c.scene==174
def main():
    p=argparse.ArgumentParser();p.add_argument('output',type=Path);p.add_argument('--window-confirmed',action='store_true');a=p.parse_args()
    assert a.window_confirmed,'Requires coordinated WS window'
    c=v=None;fixtures=set();r={'success':False,'owned_roles_only':True,'gui_verified':False,'skill':3019}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(4);v=Tracked(4);r.update(owner=c.role,observer=v.role);assert 192 not in (c.role,v.role)
        for who in (c,v):gm(who,'level 60');gm(who,'fullhp');gm(who,'fullmp');enter_private(who)
        # Pure outgoing AI/follow test, never evidence of owner defense/heal.
        gm(c,'god 1');r['owner_invincible_for_outgoing_ai_only']=True
        wait_for_private_players((c,v));equip(c,99900003);r['normal_book_learning']=learn_book_owned(c,30003,3019);learn_owned(c,3008,0);gm(c,'equiprune 3008 1');gm(c,'additem 40103 30')
        r['acknowledged_skills']={str(k):c.book[k].copy() for k in (3019,3008)}
        c.drain(.3);assert material(c)>=15,'Insufficient actual bag rune durability'
        before=material(c);at=len(c.received);point_cast(c,3019,*c.position);c.drain(2);v.drain(.1)
        spawned=pets(c);assert len(spawned)==1,('No single true9291 pet',spawned)
        first=next(iter(spawned));r['first_pet']=first
        assert before-material(c)==5,'Actual five-point rune cost missing'
        assert first in pets(v),'Observer did not see owner-bearing pet metadata'
        r['first_metadata']=[p.hex() for k,p in c.received[at:] if k==66 and struct.unpack_from('<I',p,2)[0]==first]
        assert r['first_metadata'],'No actual66 metadata'
        # Real movement must move owner AND pet and close their distance.
        owner_start=c.position;pet_start=c.actors[first]
        movement_at=len(c.received)
        for step in range(4):
            target=(c.position[0]-64,c.position[1]);c.game.send(struct.pack('<HHH',17,target[1],target[0]));c.drain(1.5);v.drain(.05)
        r['movement']={'owner_start':owner_start,'owner_end':c.position,'pet_start':pet_start,'pet_end':c.actors.get(first),'frames':[{'id':k,'hex':p.hex()} for k,p in c.received[movement_at:] if k in (46,47,48,49,50,51)]}
        deadline=time.monotonic()+10
        while time.monotonic()<deadline and first in c.actors and max(abs(c.actors[first][i]-c.position[i]) for i in (0,1))>64:c.drain(.5)
        assert c.position!=owner_start,'Owner normal movement did not occur'
        assert first in c.actors and c.actors[first]!=pet_start,'Pet did not actually move'
        assert max(abs(c.actors[first][i]-c.position[i]) for i in (0,1))<=64,'Pet failed to catch owner'
        r['follow']={'owner_start':owner_start,'owner_end':c.position,'pet_start':pet_start,'pet_end':c.actors[first]}
        # No internal summon/damage call: owner normal slash establishes target,
        # existing saved-pet AI must cast its own real attack and hurt it.
        target=spawn_owned_npc(c,951);fixtures.add(target);at=len(c.received);deadline=time.monotonic()+24;serial=1
        while time.monotonic()<deadline:
            cast(c,3000,target,serial);serial=(serial+1)&255;c.drain(1.2)
            if any(h['caster']==first and h['target']==target and h['delta']<0 for h in hits(c.received[at:])):break
        r['pet_hits']=[h for h in hits(c.received[at:]) if h['caster']==first and h['target']==target and h['delta']<0]
        assert r['pet_hits'],'Saved-pet AI never dealt real damage'
        if target not in c.dead:gm(c,f'kill {target}') # cleanup only, not skill evidence
        fixtures.discard(target)
        # Add the second pet through the same normal paid request.
        c.drain(5);point_cast(c,3019,*c.position,2);c.drain(2);assert len(pets(c))==2
        two=pets(c);gm(c,'fullmp');before_mp=mp(c.received);before_material=material(c);at=len(c.received);error=len(c.errors)
        c.drain(5);point_cast(c,3019,*c.position,3);c.drain(1)
        r['cap']={'before':sorted(two),'after':sorted(pets(c)),'errors':c.errors[error:],'mp_before':before_mp,'mp_after':mp(c.received),'material_before':before_material,'material_after':material(c)}
        assert pets(c)==two and c.errors[error:]==['Game returned error 1294'],'Cap did not reject before cast'
        assert material(c)==before_material and mp(c.received)==before_mp,'Rejected cap request consumed resources'
        # Normal return-stone request exercises pack/recover across scenes.
        scene_before=c.scene;gm(c,'additem 80202 1')
        stone=next(i for i in inventory(c.received) if i['template']==80202)
        mark=len(c.received);c.game.send(struct.pack('<HBB',45,stone['container'],stone['slot']))
        assert c.wait(41,seconds=15),'Return stone did not enter scene load'
        c.actors.clear();c.npcs.clear();c.dead.clear()
        c.game.send(struct.pack('<HH',642,0));assert c.wait(39,seconds=15);c.drain(2)
        r['normal_map_change']={'from':scene_before,'to':c.scene,'pets':sorted(pets(c))}
        assert c.scene!=scene_before and len(pets(c))==2,'Saved pets missing after normal return stone'
        # Both actual native zero offline grace and reference Setup.ini
        # 下线宝宝不死=False require logout cleanup, not pet persistence.
        c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,seconds=20);assert c.wait(1004)
        r['pre_save_errors']=list(c.errors)
        c.actors.clear();c.npcs.clear();c.dead.clear();c.received.clear();c.errors.clear();c.enter();c.drain(1)
        r['saved_reentry_pets']=sorted(pets(c));assert not pets(c),'Logout policy failed to clear pets'
        assert not any(k==94 and struct.unpack_from('<H',p,6)[0]==3019 for k,p in c.received),'Reentry unexpectedly cast3019'
        c.game.send(struct.pack('<HI',1007,0x5802));assert c.wait(1010),'Connection lost'
        r['success_notifications']=[e for e in c.errors if e=='Game returned error 9473']
        r['errors']=[e for e in c.errors if e!='Game returned error 9473']
        assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=c.errors if c else [])
    finally:
        if c:
            for obj in fixtures:
                if obj not in c.dead:
                    try:gm(c,f'kill {obj}')
                    except Exception:pass
            c.close()
        if v:v.close()
        secrets.token_hex=original;a.output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':raise SystemExit(main())

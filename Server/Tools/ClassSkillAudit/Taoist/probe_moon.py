"""Actual Moon templates, assist, following and native finite expiry."""
from pathlib import Path
import argparse,json,secrets,struct,sys,time,traceback
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from live_helpers import Checked,learn_owned,learn_book_owned
from probe_skills import gm,inventory,spawn_owned_npc,wait_for_private_players
from probe_archer_reactive import cast,hits,auras
from probe_rogue_core import point_cast,attributes
from probe_core import equip,material,mp
from probe_pet import enter_private,pets as core_pets

def main():
    p=argparse.ArgumentParser();p.add_argument('output',type=Path);p.add_argument('--rune',type=int,choices=range(4),default=0);p.add_argument('--coexist',action='store_true');p.add_argument('--window-confirmed',action='store_true');a=p.parse_args();assert a.window_confirmed
    c=v=None;target=None;r={'success':False,'rune':a.rune,'gui_verified':False,'owned_roles_only':True,'lifetime_reconstructed':True}
    old=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else old(n)
    try:
        c=Checked(4);v=Checked(4);r.update(owner=c.role,observer=v.role);assert 192 not in (c.role,v.role)
        for who in (c,v):gm(who,'level 60');gm(who,'fullhp');gm(who,'fullmp');enter_private(who)
        wait_for_private_players((c,v));equip(c,99900003);learn_owned(c,3028,0)
        r['normal_book_learning']=learn_book_owned(c,33017,3024)
        if a.rune:gm(c,f'equiprune 3024 {a.rune}')
        gm(c,'additem 40103 30');r['rank']=c.book[3024].copy()
        if a.coexist:
            learn_owned(c,3019,0)
            for serial in (40,41):
                point_cast(c,3019,*c.position,serial);c.drain(2);v.drain(.1);c.drain(5)
            r['core_pets_before_moon']=sorted(core_pets(c));assert len(core_pets(c))==2,'Two normal core summons did not exist before Moon'
        expected_lifetime=max(30,min(180,30+attributes(c.received)[11]));r['expected_reconstructed_seconds']=expected_lifetime
        before=material(c);before_mp=mp(c.received);mark=len(c.received);started=time.monotonic();point_cast(c,3024,*c.position);c.drain(2);v.drain(.1)
        pets={o for o,n in c.npcs.items() if n.get('template')==2481+a.rune and o in c.actors}
        assert len(pets)==1,('No exact Moon template',pets,c.errors)
        pet=next(iter(pets));r['pet']=pet;assert pet in v.actors,'Observer did not see Moon'
        if a.coexist:assert len(core_pets(c))==2 and len(pets)==1,'Moon displaced a native core pet'
        mp_updates=[struct.unpack_from('<i',b,2)[0] for k,b in c.received[mark:] if k==79]
        r['resources']={'runes_before':before,'runes_after':material(c),'mp_before':before_mp,'mp_after':mp(c.received),'mp_updates':mp_updates}
        assert before-material(c)==5,'Moon did not consume five actual bag rune points'
        assert any(value<before_mp for value in mp_updates),'No actual Moon MP debit observed'
        r['metadata']=[b.hex() for k,b in c.received[mark:] if k==66 and struct.unpack_from('<I',b,2)[0]==pet];assert r['metadata']
        if a.rune==3:
            # Current reference growth table gives800 atpetlevel0; the
            # explicitly documented extra-HP reconstruction doubles it.
            r['moon_god_max_hp']=[struct.unpack_from('<I',bytes.fromhex(b),12)[0] for b in r['metadata']]
            assert max(r['moon_god_max_hp'])>=1600,'MoonGod metadata does not expose reconstructed increased HP'
            r['hp_boundary']='Reference base800 is doubled before native additive/percent modifiers; total HP is not asserted to be exactly twice the ordinary Moon.'
        owner_start=c.position;pet_start=c.actors[pet]
        r['movement_attempts']=[]
        for dx,dy in [(-64,0),(0,64),(64,0),(0,-64)]*2:
            x,y=c.position;c.game.send(struct.pack('<HHH',17,y+dy,x+dx));c.drain(.8);v.drain(.05)
            r['movement_attempts'].append({'from':(x,y),'requested':(x+dx,y+dy),'actual':c.position})
            if max(abs(c.position[i]-owner_start[i]) for i in (0,1))>=64:break
        c.drain(2);r['follow']={'owner_start':owner_start,'owner_end':c.position,'pet_start':pet_start,'pet_end':c.actors.get(pet)}
        assert c.position!=owner_start and c.actors.get(pet)!=pet_start,'Actual owner and Moon did not move'
        assert pet in c.actors and max(abs(c.actors[pet][i]-c.position[i]) for i in (0,1))<=64,'Moon did not catch owner'
        target=spawn_owned_npc(c,951);mark=len(c.received);until=time.monotonic()+15;serial=1
        while time.monotonic()<until:
            cast(c,3028,target,serial);serial+=1;c.drain(3.5);v.drain(.05)
            if any(h['caster']==pet and h['target']==target and h['delta']<0 for h in hits(c.received[mark:])):
                if a.rune!=2 or any(h['caster']==pet and h['spell']==60690 for h in hits(c.received[mark:])):break
        r['assist_hits']=[h for h in hits(c.received[mark:]) if h['caster']==pet and h['target']==target]
        r['owner_hits']=[h for h in hits(c.received[mark:]) if h['caster']==c.role and h['target']==target]
        assert any(h['delta']<0 for h in r['owner_hits']),'Owner normal ranged attack did not establish a real target'
        assert any(h['delta']<0 and h['spell'] in (6068,6069,6070) for h in r['assist_hits']),'Moon never dealt actual own-spell damage'
        if a.rune==2:
            r['moon_demon_states']=[s for s in auras(c.received[mark:],target) if s['aura']==60690]
            r['moon_demon_area_hits']=[h for h in r['assist_hits'] if h['spell']==60690]
            assert any(s['duration']==3000 for s in r['moon_demon_states']),'Actual three-second MoonDemon state missing'
        if target not in c.dead:gm(c,f'kill {target}') # cleanup after real damage evidence
        target=None
        # Same normal request must observe the original five-minute CD.
        error=len(c.errors);old_runes=material(c);old_mp=mp(c.received);point_cast(c,3024,*c.position,20);c.drain(.6)
        r['cooldown_errors']=c.errors[error:];assert c.errors[error:]==['Game returned error 1306']
        assert material(c)==old_runes and mp(c.received)==old_mp,'Rejected Moon consumed resources'
        scene=c.scene;gm(c,'additem 80202 1');stone=next(i for i in inventory(c.received) if i['template']==80202)
        map_mark=len(c.received);c.actors.clear();c.npcs.clear()
        c.game.send(struct.pack('<HBB',45,stone['container'],stone['slot']));assert c.wait(41,seconds=15)
        c.game.send(struct.pack('<HH',642,0));assert c.wait(39,seconds=15);c.drain(3)
        transferred={o for o,n in c.npcs.items() if n.get('template')==2481+a.rune and o in c.actors}
        r['map_change']={'from':scene,'to':c.scene,'original_pet':pet,'pets':sorted(transferred),'frames':[{'id':k,'hex':b.hex()} for k,b in c.received[map_mark:] if k in (60,62,63,65,66)]}
        assert c.scene!=scene and len(transferred)==1,'Moon did not survive normal map change'
        if a.coexist:
            r['core_pets_after_map']=sorted(core_pets(c));assert len(core_pets(c))==2,'Core pets lost during Moon map transfer'
        pet=next(iter(transferred))
        until=started+expected_lifetime+5
        while pet in c.actors and time.monotonic()<until:c.drain(.25)
        r['expiry_seconds']=time.monotonic()-started
        assert pet not in c.actors and expected_lifetime-2<=r['expiry_seconds']<=expected_lifetime+5,'Natural Moon expiry missing or outside reconstructed boundary'
        if a.coexist:
            r['core_pets_after_moon_expiry']=sorted(core_pets(c));assert len(core_pets(c))==2,'Moon expiry removed independent native core pets'
        r['errors']=[e for e in c.errors if e not in ('Game returned error 9473','Game returned error 1306')];assert not r['errors'],r['errors']
        c.game.send(struct.pack('<HI',1007,0x5805));assert c.wait(1010);r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=c.errors if c else [])
    finally:
        if c and target and target not in c.dead:
            try:gm(c,f'kill {target}')
            except Exception:pass
        for who in (v,c):
            if who:who.close()
        secrets.token_hex=old;a.output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({k:r[k] for k in ('success','rune','owner','pet','rank','assist_hits','expiry_seconds','error') if k in r},ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':raise SystemExit(main())

"""Normal native Skeleton/Beast summon, AI, cap/resources and lifecycle."""
from pathlib import Path
import argparse,json,secrets,struct,sys,time,traceback
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from live_helpers import Checked,learn_owned,learn_book_owned,equip_owned_weapon_rune
from probe_skills import gm,spawn_owned_npc,inventory,wait_for_private_players
from probe_archer_reactive import cast,hits
from probe_rogue_core import point_cast
from probe_core import equip,material,mp
from probe_pet import enter_private
from probe_archer_mines import jump

def main():
    p=argparse.ArgumentParser();p.add_argument('output',type=Path);p.add_argument('--skill',type=int,choices=(3003,3008),required=True);p.add_argument('--rune',type=int,choices=range(4),default=0);p.add_argument('--seek-strong',type=int,default=1);p.add_argument('--weapon',type=int,choices=(99900038,99900027),default=99900038);p.add_argument('--fixed-fixture',action='store_true');p.add_argument('--require-strong',action='store_true');p.add_argument('--window-confirmed',action='store_true');a=p.parse_args();assert a.window_confirmed and 1<=a.seek_strong<=8
    assert a.seek_strong==1 or (a.skill,a.rune) in ((3003,2),(3008,3))
    c=v=None;target=None;r={'success':False,'skill':a.skill,'rune':a.rune,'owned_roles_only':True,'gui_verified':False,'god_for_outgoing_only':True}
    expected={3003:{0:9290,1:9292,2:9293,3:9294},3008:{0:9291,1:9298,2:9300,3:9299}}[a.skill][a.rune]
    def pets():return {o for o,n in c.npcs.items() if n.get('template')==expected and n.get('host')==c.role and o in c.actors and o not in c.dead}
    old=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else old(n)
    try:
        c=Checked(4);v=Checked(4);r.update(owner=c.role,observer=v.role,expected_template=expected);assert 192 not in (c.role,v.role)
        for who in (c,v):gm(who,'level 60');gm(who,'fullhp');gm(who,'fullmp');enter_private(who)
        wait_for_private_players((c,v));gm(c,'god 1');equip(c,a.weapon);r['weapon']=a.weapon
        if a.fixed_fixture:
            jump(c,32592,3536);jump(v,32656,3536);c.drain(.5);v.drain(.1)
            r['before_summon_fixture']={'owner':c.position,'observer':v.position,'gm_position_before_effect_only':True}
        for sid in (3101,3022):
            if sid in c.book:gm(c,f'forgetspell {sid}')
        learn_owned(c,3028,0);r['normal_book_learning']=learn_book_owned(c,33003 if a.skill==3003 else 33008,a.skill)
        if a.rune:
            if a.seek_strong>1:r['physical_rune_fixture']=equip_owned_weapon_rune(c,a.skill,a.rune)
            else:gm(c,f'equiprune {a.skill} {a.rune}')
        gm(c,'additem 40103 30');r['natural_attempts']=[]
        for attempt in range(1,a.seek_strong+1):
            before=material(c);point_cast(c,a.skill,*c.position,attempt);c.drain(3);v.drain(.1)
            r['natural_attempts'].append({'attempt':attempt,'actual_templates':[n.get('template') for o,n in c.npcs.items() if o in c.actors and o not in c.dead],'paid_runes':before-material(c),'actual_book':dict(c.book.get(a.skill,{}))})
            if pets() or attempt==a.seek_strong:break
            # Native offline policy clears the previous pet. No GM death,
            # probability override or cooldown reset is used to seek a branch.
            c.received.clear();c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,seconds=20);assert c.wait(1004)
            c.actors.clear();c.npcs.clear();c.dead.clear();c.received.clear();c.errors.clear();c.enter();c.drain(1)
            if c.scene!=174:enter_private(c)
            for sid in (3101,3022):
                if sid in c.book:gm(c,f'forgetspell {sid}')
            assert c.book.get(a.skill,{}).get('rune')==a.rune,'Summon rune did not persist on normal relog'
            gm(c,'fullmp');v.drain(.1)
        r['actual_templates']={str(o):n.get('template') for o,n in c.npcs.items() if o in c.actors}
        if a.require_strong:assert len(pets())==1,'Required natural strong branch was not observed'
        # Shipped WS expressly says these are chance summons. A normal base
        # pet is an authored branch, not a diagnosed empty handler or AI bug.
        if not pets() and (a.skill,a.rune) in ((3003,2),(3008,3)):
            fallback=9290 if a.skill==3003 else 9291
            actual=[o for o,n in c.npcs.items() if n.get('template')==fallback and n.get('host')==c.role and o in c.actors and o not in c.dead]
            if len(actual)==1:
                r['strong_branch_observed']=False;r['natural_fallback_template']=fallback;expected=fallback
        elif (a.skill,a.rune) in ((3003,2),(3008,3)):r['strong_branch_observed']=True
        assert len(pets())==1,'Normal paid cast did not create exact native pet template'
        pet=next(iter(pets()));r['first_pet']=pet;assert pet in v.actors,'Observer did not see native saved pet'
        cost=1 if a.skill==3003 else (3 if a.rune==1 else 5);r['rune_cost']=before-material(c);assert r['rune_cost']==cost
        origin=c.position;start=c.actors[pet]
        r['movement_attempts']=[]
        for dx,dy in [(-64,0)]*4+[(0,64)]*4+[(64,0)]*4+[(0,-64)]*4:
            x,y=c.position;c.game.send(struct.pack('<HHH',17,y+dy,x+dx));c.drain(.8);v.drain(.05)
            r['movement_attempts'].append({'from':(x,y),'requested':(x+dx,y+dy),'actual':c.position})
            if max(abs(c.position[i]-origin[i]) for i in (0,1))>=128:break
        until=time.monotonic()+10
        while pet in c.actors and max(abs(c.actors[pet][i]-c.position[i]) for i in (0,1))>64 and time.monotonic()<until:c.drain(.5)
        c.drain(2);r['follow']={'owner_start':origin,'owner_end':c.position,'pet_start':start,'pet_end':c.actors.get(pet)}
        assert max(abs(c.position[i]-origin[i]) for i in (0,1))>=96,'Owner did not move beyond native two-grid follow allowance'
        assert c.position!=origin and c.actors.get(pet)!=start and max(abs(c.actors[pet][i]-c.position[i]) for i in (0,1))<=64,'Actual owner/pet following failed'
        target=spawn_owned_npc(c,951);mark=len(c.received);until=time.monotonic()+18;serial=10
        while time.monotonic()<until:
            cast(c,3028,target,serial);serial+=1;c.drain(3.5);v.drain(.05)
            if any(h['caster']==pet and h['target']==target and h['delta']<0 for h in hits(c.received[mark:])):break
        r['pet_hits']=[h for h in hits(c.received[mark:]) if h['caster']==pet and h['target']==target and h['delta']<0]
        assert r['pet_hits'],'Native pet AI never dealt actual damage'
        if target not in c.dead:gm(c,f'kill {target}')
        target=None
        if a.rune==0:
            c.drain(5);second_before={'runes':material(c),'mp':mp(c.received)};mark=len(c.received);point_cast(c,a.skill,*c.position,2);c.drain(3)
            r['second_cast']={'before':second_before,'events':[(k,p.hex()) for k,p in c.received[mark:] if k in (79,96,97,98,99,100,101,102,103,104,1294,3003)],'pets':sorted(pets()),'actors':{str(o):c.actors.get(o) for o in c.npcs},'dead':sorted(c.dead),'errors':list(c.errors),'position':c.position,'runes':material(c),'mp':mp(c.received)}
            assert len(pets())==2,'Second normal summon did not leave two live native pets; inspect second_cast'
            two=pets();c.drain(5);gm(c,'fullmp');old_mp=mp(c.received);old_runes=material(c);err=len(c.errors);point_cast(c,a.skill,*c.position,31);c.drain(1.5)
            r['capacity']={'before':sorted(two),'after':sorted(pets()),'errors':c.errors[err:],'mp_before':old_mp,'mp_after':mp(c.received),'runes_before':old_runes,'runes_after':material(c)}
            assert pets()==two and c.errors[err:]==['Game returned error 1294'],'Full native pet cap did not reject before cast'
            assert material(c)==old_runes and mp(c.received)==old_mp,'Rejected native pet cap consumed resources'
        scene=c.scene;gm(c,'additem 80202 1');stone=next(i for i in inventory(c.received) if i['template']==80202)
        c.game.send(struct.pack('<HBB',45,stone['container'],stone['slot']));assert c.wait(41,seconds=15);c.game.send(struct.pack('<HH',642,0));assert c.wait(39,seconds=15);c.drain(3)
        r['map_change']={'from':scene,'to':c.scene,'pets':sorted(pets())};assert c.scene!=scene and len(pets())==(2 if a.rune==0 else 1),'Native pets lost on normal return stone'
        c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,seconds=20);assert c.wait(1004);c.actors.clear();c.npcs.clear();c.dead.clear();c.received.clear();c.errors.clear();c.enter();c.drain(1)
        assert not pets(),'Native zero offline grace did not clear pets on normal relog'
        if 'physical_rune_fixture' in r:
            r['rune_after_normal_relog']=dict(c.book.get(a.skill,{}))
            assert c.book.get(a.skill,{}).get('rune')==a.rune,'Physical equipment rune did not restore after normal relog'
            if a.require_strong:
                before=material(c);point_cast(c,a.skill,*c.position,80);c.drain(3)
                allowed={expected} if a.weapon==99900027 else {expected,9290 if a.skill==3003 else 9291}
                restored={o:n['template'] for o,n in c.npcs.items() if n.get('host')==c.role and n.get('template') in allowed and o in c.actors and o not in c.dead}
                r['post_relog_paid_cast']={'expected_templates':sorted(allowed),'actual_pets':restored,'rune_cost':before-material(c)}
                assert len(restored)==1 and before-material(c)==cost,'Normal restored rune did not summon/pay correctly'
        r['errors']=[e for e in c.errors if e!='Game returned error 9473'];assert not r['errors'],r['errors'];c.game.send(struct.pack('<HI',1007,0x5810));assert c.wait(1010);r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=c.errors if c else [])
    finally:
        if c and target and target not in c.dead:
            try:gm(c,f'kill {target}')
            except Exception:pass
        for who in (v,c):
            if who:who.close()
        secrets.token_hex=old;a.output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({k:r[k] for k in ('success','skill','rune','owner','actual_templates','pet_hits','capacity','error') if k in r},ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':raise SystemExit(main())

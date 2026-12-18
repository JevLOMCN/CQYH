"""King skeleton death explosion from normal paid player damage, no forced HP/death."""
from pathlib import Path
import argparse,json,secrets,struct,sys,time,traceback
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from live_helpers import Checked,learn_owned,learn_book_owned
from probe_skills import gm,wait_for_private_players
from probe_archer_mines import jump
from probe_archer_reactive import cast,hits,auras
from probe_rogue_core import point_cast
from probe_core import equip
from probe_pet import enter_private
def main():
    p=argparse.ArgumentParser();p.add_argument('output',type=Path);p.add_argument('--rune',type=int,choices=(1,3),default=1);p.add_argument('--window-confirmed',action='store_true');a=p.parse_args();assert a.window_confirmed
    c=v=None;r={'success':False,'owned_roles_only':True,'gui_verified':False,'invincible':False,'direct_hp_or_death_used':False}
    old=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else old(n)
    try:
        c=Checked(4);v=Checked(4);r.update(owner=c.role,attacker=v.role);assert 192 not in (c.role,v.role)
        for who in (c,v):
            gm(who,'level 60');gm(who,'fullhp');gm(who,'fullmp');gm(who,'pk 3');enter_private(who);equip(who,99900038);gm(who,'additem 40103 30')
            for sid in (3101,3022):
                if sid in who.book:gm(who,f'forgetspell {sid}')
        jump(v,c.position[0]-64,c.position[1]);c.drain(1);v.drain(.1);wait_for_private_players((c,v))
        r['rune']=a.rune;r['book']=learn_book_owned(c,33003,3003);gm(c,f'equiprune 3003 {a.rune}');learn_owned(v,3028,1)
        if a.rune==3:equip(v,99900021) # Actual level26 Silver Snake, Tao1..3; avoid lethal threshold crossing.
        point_cast(c,3003,*c.position);c.drain(3);v.drain(.1)
        template=9292 if a.rune==1 else 9294
        pet=next(o for o,n in c.npcs.items() if n.get('template')==template and o in c.actors);r['pet']=pet;r['initial_states']=auras(c.received,pet)
        mark=len(c.received);until=time.monotonic()+120;serial=1
        while time.monotonic()<until and pet not in c.dead:
            cast(v,3028,pet,serial);serial+=1;v.drain(3.5);c.drain(.2)
            if a.rune==3 and any(s['aura']==60571 for s in auras(c.received[mark:],pet)):break
        c.drain(4);v.drain(.1)
        actual=hits(c.received[mark:]);r['all_incoming']=[h for h in actual if h['caster']==v.role and h['target']==pet];r['normal_incoming']=[h for h in r['all_incoming'] if h['delta']<0]
        r['explosion']=[h for h in actual if h['caster']==pet and h['spell']==6051 and h['delta']<0]
        r['pet_dead']=pet in c.dead;r['errors']=[e for e in c.errors+v.errors if e!='Game returned error 9473']
        assert r['normal_incoming'],'No normal paid incoming damage to pet'
        if a.rune==1:
            assert r['pet_dead'],'Pet did not die from normal damage within bounded window'
            assert r['explosion'],'Actual native death6051 dealt no damage'
        else:
            transform=next((s for s in auras(c.received[mark:],pet) if s['aura']==60571),None);r['transform']=transform
            assert transform and pet not in c.dead,'Natural nonlethal incoming damage did not trigger60571'
            v.close();v=None # Remove the attacker normally; leave owner online for actual expiry.
            until=time.monotonic()+transform.get('duration',60000)/1000+5
            while time.monotonic()<until and not any(s['aura']==60572 for s in auras(c.received[mark:],pet)):c.drain(.5)
            weak=next((s for s in auras(c.received[mark:],pet) if s['aura']==60572),None);r['weakness']=weak
            removed=lambda instance:any(k==117 and struct.unpack_from('<II',b,2)==(pet,instance) for k,b in c.received[mark:])
            assert removed(transform['instance']) and weak,'Natural transform expiry did not enter weakness'
            until=time.monotonic()+weak.get('duration',30000)/1000+5
            while time.monotonic()<until and not removed(weak['instance']):c.drain(.5)
            assert removed(weak['instance']),'Weakness did not naturally expire'
            r['weakness_natural_expiry']=True;r['unquantified']='Visual form, exact defense values and repeated-hit retrigger exclusion during weakness not measured.'
        c.game.send(struct.pack('<HI',1007,0x5811));assert c.wait(1010);r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=(c.errors if c else [])+(v.errors if v else []))
    finally:
        for who in (v,c):
            if who:who.close()
        secrets.token_hex=old;a.output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':raise SystemExit(main())

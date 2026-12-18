"""Normal33016 learning, actual max-HP gain, bounded distinct-family cap and save."""
from pathlib import Path
import argparse,json,secrets,struct,sys,traceback
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from live_helpers import Checked,learn_book_owned
from probe_skills import gm,inventory
from probe_archer_reactive import auras
from probe_rogue_core import point_cast
from probe_core import equip,mp,material
from probe_pet import enter_private
from probe_archer_mines import jump
def main():
    p=argparse.ArgumentParser();p.add_argument('output',type=Path);p.add_argument('--window-confirmed',action='store_true');a=p.parse_args();assert a.window_confirmed
    c=None;r={'success':False,'owned_roles_only':True,'gui_verified':False,'gm_direct_pet_stats':False};old=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else old(n)
    def owned():return {o:n for o,n in c.npcs.items() if n.get('host')==c.role and o in c.actors and o not in c.dead and n.get('template') in (9290,9291,2481)}
    def refresh(pet):
        mark=len(c.received);c.game.send(struct.pack('<HII',19,pet,0));c.drain(.8)
        assert any(k==66 and struct.unpack_from('<I',p,2)[0]==pet for k,p in c.received[mark:]),'No fresh owned-NPC metadata response to actual client request19'
        return dict(c.npcs[pet])
    def rejected(skill,serial):
        c.drain(5);gm(c,'fullmp');before=(mp(c.received),material(c));err=len(c.errors);point_cast(c,skill,*c.position,serial);c.drain(1.5)
        result={'skill':skill,'errors':c.errors[err:],'before':before,'after':(mp(c.received),material(c))}
        assert result['errors']==['Game returned error 1294'] and tuple(result['after'])==before,'Rejected summon paid or had wrong feedback'
        return result
    try:
        c=Checked(4);r['owner']=c.role;assert c.role!=192
        gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp');enter_private(c);jump(c,32592,3536);equip(c,99900038);gm(c,'additem 40103 30')
        assert not {o for o in c.actors if o>>28==0}-{c.role},'Foreign role'
        for sid in (3101,3022):
            if sid in c.book:gm(c,f'forgetspell {sid}')
        r['skeleton_book']=learn_book_owned(c,33003,3003);point_cast(c,3003,*c.position,1);c.drain(3)
        first=next(o for o,n in owned().items() if n['template']==9290);r['baseline']=refresh(first)
        r['domain_book']=learn_book_owned(c,33016,3022);c.drain(2);after=refresh(first);rank=c.book[3022]['level'];r['after_learning']={'book':dict(c.book[3022]),'metadata':after,'states':auras(c.received,first)}
        gain=(100,200,300,500)[rank]
        assert after['max_hp']-r['baseline']['max_hp']==gain,'Actual max HP did not gain the reference value at actual domain rank'
        assert any(s['aura']==30236 and s['caster']==c.role for s in auras(c.received,first)),'Owned30236 not visible after normal book'
        c.drain(5);point_cast(c,3003,*c.position,2);c.drain(3);assert len(owned())==2
        r['third_same_rejected']=rejected(3003,3);assert len(owned())==2
        r['beast_book']=learn_book_owned(c,33008,3008);point_cast(c,3008,*c.position,4);c.drain(3)
        core=owned();r['domain_after_additional_summon']=dict(c.book[3022]);r['three_core']={str(o):refresh(o) for o in core};assert sorted(n['template'] for n in core.values())==[9290,9290,9291],'Additional distinct-family summon missing or identical third allowed'
        assert all(any(s['aura']==30236 for s in auras(c.received,o)) for o in core),'Core pet lacks common passive aura'
        r['fourth_core_rejected']=rejected(3008,5);assert len(owned())==3
        r['moon_book']=learn_book_owned(c,33017,3024);point_cast(c,3024,*c.position,6);c.drain(2);assert len(owned())==4
        moon=next(o for o,n in owned().items() if n['template']==2481);assert not any(s['aura']==30236 for s in auras(c.received,moon)),'Moon incorrectly received core-only passive'
        before=set(owned());gm(c,'additem 80202 1');stone=next(i for i in inventory(c.received) if i['template']==80202)
        c.game.send(struct.pack('<HBB',45,stone['container'],stone['slot']));assert c.wait(41,seconds=15);c.game.send(struct.pack('<HH',642,0));assert c.wait(39,seconds=15);c.drain(3)
        r['map_change']={'scene':c.scene,'before':sorted(before),'after':sorted(owned())};assert c.scene==147 and set(owned())==before,'Normal return stone lost core/Moon pets'
        c.received.clear();c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,seconds=20);assert c.wait(1004);c.actors.clear();c.npcs.clear();c.dead.clear();c.received.clear();c.errors.clear();c.enter();c.drain(1)
        assert not owned(),'Normal offline zero grace did not clear pets'
        r['domain_after_relog']=dict(c.book.get(3022,{}));assert c.book.get(3022,{}).get('level',-1)>=0,'Domain learning lost on normal save'
        point_cast(c,3003,*c.position,7);c.drain(3);again=next(o for o,n in owned().items() if n['template']==9290);r['new_pet_after_relog']=refresh(again)
        assert any(s['aura']==30236 for s in auras(c.received,again)),'Saved learned passive did not apply to new pet'
        r['final_errors']=[e for e in c.errors if e!='Game returned error 9473'];assert not r['final_errors'],r['final_errors']
        c.game.send(struct.pack('<HI',1007,0x5814));assert c.wait(1010);r['success']=True
        r['limitations']='Exact attack bonus and natural skill-progress amount not quantitatively measured. No Rune1 poison/area or Rune2 owner extra damage claim.'
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=c.errors if c else [])
    finally:
        if c:c.close()
        secrets.token_hex=old;a.output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':raise SystemExit(main())

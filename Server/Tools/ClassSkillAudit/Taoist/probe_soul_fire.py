"""Normal33005 book, locked target/projectile, payment and repeated requests."""
from pathlib import Path
import argparse,json,secrets,struct,sys,traceback
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from live_helpers import Checked,learn_book_owned
from probe_skills import gm,spawn_owned_npc
from probe_archer_reactive import cast,hits
from probe_core import equip,mp,material
from probe_pet import enter_private
from native_config import read_table
def native_cost(rank):
    h,rs,e=read_table('D:/1.05/server-runtime-ws/bin/commonconfig/setting/spell_var.txt')
    d=next(dict(zip(h,r)) for r in rs if len(r)==len(h) and r[h.index('ID')]=='3005' and r[h.index('RuneSlotID')]=='0' and r[h.index('Level')]==str(rank))
    return next(int(d['Value'+str(i)]) for i in range(1,13) if d['Variable'+str(i)]=='satInitialCostValue')
def main():
    p=argparse.ArgumentParser();p.add_argument('output',type=Path);p.add_argument('--window-confirmed',action='store_true');a=p.parse_args();assert a.window_confirmed
    c=None;target=None;r={'success':False,'owned_roles_only':True,'gui_verified':False,'god_for_outgoing_only':True};old=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else old(n)
    try:
        c=Checked(4);r['owner']=c.role;assert c.role!=192
        gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp');enter_private(c);gm(c,'god 1');equip(c,99900038)
        assert not {o for o in c.actors if o>>28==0}-{c.role},'Foreign role'
        for sid in (3101,3022):
            if sid in c.book:gm(c,f'forgetspell {sid}')
        r['normal_book_learning']=learn_book_owned(c,33005,3005);gm(c,'additem 40103 30');target=spawn_owned_npc(c,951);gm(c,'fullmp')
        r['casting_book']=dict(c.book[3005]);assert c.book[3005]['level']==0 and c.book[3005]['rune']==0
        r['target_before']=c.actors.get(target);r['owner_before']=c.position;before_mp=mp(c.received);before_runes=material(c);mark=len(c.received);err=len(c.errors)
        cast(c,3005,target,1);c.drain(.8);cast(c,3005,target,2);c.drain(2.5)
        actual=[h for h in hits(c.received[mark:]) if h['caster']==c.role and h['target']==target and 30050<=h['spell']<=30059 and h['delta']<0]
        r['first_hits']=actual;r['repeat_errors']=c.errors[err:];r['first_payment']={'mp_before':before_mp,'mp_after':mp(c.received),'runes_before':before_runes,'runes_after':material(c)}
        assert len(actual)==1,'First cast and busy retry did not produce exactly one real terminal impact'
        assert len(r['repeat_errors'])==1,'Repeated normal request had no native rejection feedback'
        assert before_mp-mp(c.received)==2 and before_runes-material(c)==1,'Rejected retry consumed extra resources or normal cost disagreed with actual rank0'
        r['projectile_cues']=[b.hex() for k,b in c.received[mark:] if k==96 and len(b)>=10 and 30050<=struct.unpack_from('<H',b,8)[0]<=30059];assert r['projectile_cues'],'No terminal projectile notification'
        c.drain(2);mark=len(c.received);before_mp=mp(c.received);before_runes=material(c);r['casting_book_again']=dict(c.book[3005]);expected_again=native_cost(c.book[3005]['level']);cast(c,3005,target,3);c.drain(3)
        again=[h for h in hits(c.received[mark:]) if h['caster']==c.role and h['target']==target and 30050<=h['spell']<=30059 and h['delta']<0];r['ready_again_hits']=again
        r['ready_again_payment']={'mp_before':before_mp,'mp_after':mp(c.received),'expected_native_mp_cost':expected_again,'runes_before':before_runes,'runes_after':material(c)}
        assert len(again)==1 and before_mp-mp(c.received)==expected_again and before_runes-material(c)==1,'Normal cast after recovery did not hit/pay once at actual acknowledged rank'
        c.game.send(struct.pack('<HI',1007,0x5813));assert c.wait(1010);r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=c.errors if c else [])
    finally:
        if c:
            if target and target not in c.dead:
                try:gm(c,f'kill {target}')
                except Exception:pass
            c.close()
        secrets.token_hex=old;a.output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':raise SystemExit(main())

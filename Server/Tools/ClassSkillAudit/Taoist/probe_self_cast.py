"""Actual WS33/34 costs and timed self state; no network before window."""
from pathlib import Path
import argparse,json,secrets,struct,sys,traceback
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from probe_skills import gm
from probe_archer_reactive import auras
from probe_rogue_core import point_cast,attributes
from live_helpers import Checked,learn_owned
from probe_core import equip,mp,material
def main():
    p=argparse.ArgumentParser();p.add_argument('output',type=Path);p.add_argument('--skill',type=int,choices=[3015,3025],required=True);p.add_argument('--request',type=int,choices=[33,34],required=True);p.add_argument('--window-confirmed',action='store_true');a=p.parse_args();assert a.window_confirmed
    c=None;r={'success':False,'skill':a.skill,'request':a.request,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Checked(4);r['role']=c.role;assert c.role!=192;gm(c,'level 60');equip(c,99900003);learn_owned(c,a.skill,0)
        # Isolate the tested timed buff from automatic3101 probability boosts.
        if 3101 in c.book:gm(c,'forgetspell 3101');assert 3101 not in c.book
        if a.skill==3015:gm(c,'equiprune 3015 2')
        else:
            assert material(c)==0,'Missing-material fixture unexpectedly has runes'
            gm(c,'fullmp');old_mp=mp(c.received);check=len(c.received);err=len(c.errors)
            if a.request==33:c.game.send(struct.pack('<HH',33,a.skill))
            else:point_cast(c,a.skill,*c.position,0)
            c.drain(.8);r['missing_material']={'errors':c.errors[err:],'mp_before':old_mp,'mp_after':mp(c.received),'auras':auras(c.received[check:],c.role)}
            assert c.errors[err:]==['Game returned error 1308'] and mp(c.received)==old_mp and not r['missing_material']['auras'],'Missing-material request was not rejected before payment'
            c.errors.clear();gm(c,'additem 40103 30')
        gm(c,'fullmp');c.drain(.2);before_mp=mp(c.received);before_material=material(c);before_attrs=attributes(c.received);at=len(c.received)
        def send(serial):
            if a.request==33:c.game.send(struct.pack('<HH',33,a.skill))
            else:point_cast(c,a.skill,*c.position,serial)
        send(1);c.drain(1.3)
        aura_id=30150 if a.skill==3015 else 30250
        states=[s for s in auras(c.received[at:],c.role) if s['aura']==aura_id]
        assert len(states)==1,('No unique actual self aura',states,c.errors)
        expected_ms=8000 if a.skill==3015 else 25000
        assert abs(states[0]['duration']-expected_ms)<=63,states
        cost=14 if a.skill==3015 else 50
        observed_mp=[struct.unpack_from('<i',p,2)[0] for k,p in c.received[at:] if k==79]
        r['resource']={'before_mp':before_mp,'mp_updates':observed_mp,'last_mp':mp(c.received),'before_rune':before_material,'after_rune':material(c)}
        assert before_mp is not None and before_mp-cost in observed_mp,'Actual expected initial MP debit not observed'
        assert before_material-material(c)==(0 if a.skill==3015 else 5),'Wrong actual bag rune cost'
        r['state']=states[0];r['rank']=c.book[a.skill];after_attrs=attributes(c.received);r['attributes']={'before':before_attrs,'after':after_attrs}
        if a.skill==3015:assert after_attrs[10]>before_attrs[10] and after_attrs[11]>before_attrs[11],'Wuji actual Tao attributes unchanged'
        # No .cd override; same request must preserve original cooldown.
        at_retry=len(c.received);err=len(c.errors);resource=material(c);send(2);c.drain(.7)
        r['cooldown_errors']=c.errors[err:];assert r['cooldown_errors']==['Game returned error 1306']
        assert material(c)==resource,'Cooldown rejection consumed materials'
        assert not auras(c.received[at_retry:],c.role),'Rejected request recreated state'
        c.drain(8 if a.skill==3015 else 25)
        removed=any(k==117 and struct.unpack_from('<II',p,2)==(c.role,states[0]['instance']) for k,p in c.received[at:])
        assert removed,'Natural self-state expiry missing'
        if a.skill==3015:
            final=attributes(c.received);assert (final[10],final[11])==(before_attrs[10],before_attrs[11]),'Wuji Tao failed to roll back'
        c.game.send(struct.pack('<HI',1007,0x5803));assert c.wait(1010),'Connection lost'
        r['errors']=c.errors;assert c.errors==['Game returned error 1306'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=c.errors if c else [])
    finally:
        if c:c.close()
        secrets.token_hex=original;a.output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':raise SystemExit(main())

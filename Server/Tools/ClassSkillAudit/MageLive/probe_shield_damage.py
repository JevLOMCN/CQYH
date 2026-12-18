"""Compare real ordinary attacks before/during/after Mage shield."""
from pathlib import Path
import argparse,json,secrets,struct,sys,time,traceback
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent));sys.path.insert(0,str(HERE.parent/'Taoist'))
from live_helpers import Checked,learn_owned
from probe_skills import gm,inventory,wait_for_private_players
from probe_archer_reactive import cast,auras,hits
from fixtures import runtime_stamp

def pump(players,seconds):
    end=time.monotonic()+seconds
    while time.monotonic()<end:
        for c in players:c.drain(min(.1,max(.01,end-time.monotonic())))

def main():
    p=argparse.ArgumentParser();p.add_argument('output',type=Path);p.add_argument('--window-confirmed',action='store_true');a=p.parse_args();assert a.window_confirmed
    r=dict(success=False,owned_roles_only=True,gui_verified=False,damage_coefficient_quantified=False);c=v=None
    old=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else old(n)
    try:
        r.update(runtime_stamp());c=Checked(1);v=Checked(1);players=(c,v);r.update(attacker=c.role,victim=v.role);assert 192 not in (c.role,v.role)
        for who in players:
            gm(who,'level 60');gm(who,'fullhp');gm(who,'fullmp');gm(who,'pk 3');gm(who,'additem 99900003 1')
            w=next(i for i in inventory(who.received) if i['template']==99900003 and i['container']!=0);who.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert who.wait(129)
            gm(who,'jump sncs1');who.game.send(struct.pack('<HH',642,0));assert who.wait(39)
        pump(players,.5);wait_for_private_players(players)
        if 2558 in c.book:gm(c,'forgetspell 2558')
        learn_owned(c,2533,3);learn_owned(v,2535,0)
        r['samples']={};serial=0
        for phase,count in (('baseline',4),('shield',3),('expired',2)):
            gm(v,'fullhp');gm(c,'fullmp')
            if phase=='shield':
                at=len(v.received);cast(v,2535,v.role);pump(players,1)
                state=next(s for s in auras(v.received[at:],v.role) if s['aura']==25350);r['shield']=state;expires=time.monotonic()+state['duration']/1000
            if phase=='expired':
                pump(players,max(0,expires-time.monotonic())+2)
            records=[]
            for _ in range(count):
                serial+=1;at=len(c.received);vat=len(v.received);errors=len(c.errors);cast(c,2533,v.role,serial);pump(players,5)
                batch=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['target']==v.role and h['spell']==2533]
                removed=phase=='shield' and any(k==117 and len(b)==10 and struct.unpack_from('<II',b,2)==(v.role,state['instance']) for k,b in v.received[vat:])
                if removed:
                    # Native Bullet80 shortens the actual shield lifetime on
                    # each hit. The breaking/expiring window is not a stable
                    # shield-on sample; retain it separately rather than
                    # pretending all requests inside the original17s are protected.
                    r['native_shield_removal_window']=batch
                    break
                records.extend(batch)
                assert not c.errors[errors:],c.errors[errors:]
            r['samples'][phase]=records
            assert any(h['delta']<0 for h in records),('No real damage sample',phase)
        values={key:[-h['delta'] for h in rows if h['delta']<0] for key,rows in r['samples'].items()}
        r['actual_damage']=values
        assert max(values['shield'])<min(values['baseline']),'No observable shield damage reduction'
        assert min(values['expired'])>max(values['shield']),'Shield reduction did not end naturally'
        for who in players:who.game.send(struct.pack('<HI',1007,0x5823));assert who.wait(1010)
        r['success']=True
    except Exception as e:r.update(error=str(e),traceback=traceback.format_exc(),attacker_errors=c.errors if c else [],victim_errors=v.errors if v else [])
    finally:
        for who in (v,c):
            if who:who.close()
        secrets.token_hex=old;a.output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf8')
    print(json.dumps(r));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

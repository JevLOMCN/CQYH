"""Natural3101 roll, self/pet state, rollback and persisted event cooldown."""
from pathlib import Path
import argparse,json,secrets,struct,sys,time,traceback
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from live_helpers import Checked,learn_owned
from probe_skills import gm
from probe_archer_reactive import cast,auras
from probe_rogue_core import attributes,point_cast
from probe_core import equip
from probe_pet import enter_private,pets

def main():
    p=argparse.ArgumentParser();p.add_argument('output',type=Path);p.add_argument('--window-confirmed',action='store_true');a=p.parse_args();assert a.window_confirmed
    c=None;r={'success':False,'owned_roles_only':True,'gui_verified':False,'natural_rng_only':True}
    old=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else old(n)
    try:
        c=Checked(4);r['role']=c.role;assert c.role!=192;gm(c,'level 60');gm(c,'fullmp');enter_private(c);equip(c,99900038)
        if 3101 in c.book:gm(c,'forgetspell 3101')
        learn_owned(c,3019,0);gm(c,'additem 40103 30');point_cast(c,3019,*c.position);c.drain(2);assert len(pets(c))==1
        pet=next(iter(pets(c)));r['pet']=pet;learn_owned(c,3002,0);learn_owned(c,3101,0)
        before=attributes(c.received);mark=len(c.received);r['before_attributes']=before
        for serial in range(1,81):
            cast(c,3002,c.role,serial);c.drain(2.5)
            states=[s for s in auras(c.received[mark:],c.role) if s['aura']==31010]
            if states:break
        r['attempts_to_natural_proc']=serial;assert states,'No natural10percent3101 proc within80 normal paid heals'
        proc=time.monotonic();state=states[0];r['self_state']=state
        r['pet_states']=[s for s in auras(c.received[mark:],pet) if s['aura']==31010]
        assert len(states)==1 and state['duration']==20000 and r['pet_states'],'No unique20second self and pet states'
        after=attributes(c.received);r['boosted_attributes']=after
        assert after[11]>before[11],'Actual maximum Tao did not increase'
        assert all(after[i]==before[i]+3 for i in (2,3,4,5)),'Actual physical/magic defenses did not gain nativeX3=3'
        cd=[s for s in auras(c.received[mark:],c.role) if s['aura']==31011];r['cooldown_states']=cd
        assert len(cd)==1 and cd[0]['duration']==60000,'Missing natural60second event cooldown state'
        c.drain(21);final=attributes(c.received);r['expired_attributes']=final
        assert all(final[i]==before[i] for i in (2,3,4,5,10,11)),'Natural resonance expiry did not roll attributes back'
        assert any(k==117 and struct.unpack_from('<II',b,2)==(c.role,state['instance']) for k,b in c.received[mark:]),'No natural self state removal'
        # Normal save/reentry; aura indicator is intentionally not persisted,
        # but native event CD must prevent a fresh proc before60seconds.
        c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,seconds=20);assert c.wait(1004)
        c.received.clear();c.actors.clear();c.npcs.clear();c.enter();c.drain(.5);r['reentry_rank']=c.book.get(3101)
        mark=len(c.received)
        for serial in range(90,95):cast(c,3002,c.role,serial);c.drain(2.5)
        r['elapsed_since_proc']=time.monotonic()-proc;assert r['elapsed_since_proc']<55,'Cooldown assertion exceeded its valid time window'
        assert not [s for s in auras(c.received[mark:],c.role) if s['aura']==31010],'Normal relog reset event cooldown'
        r['errors']=[e for e in c.errors if e!='Game returned error 9473'];assert not r['errors'],r['errors']
        c.game.send(struct.pack('<HI',1007,0x5806));assert c.wait(1010);r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=c.errors if c else [])
    finally:
        if c:c.close()
        secrets.token_hex=old;a.output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({k:r[k] for k in ('success','role','attempts_to_natural_proc','elapsed_since_proc','error') if k in r}));return 0 if r['success'] else 1
if __name__=='__main__':raise SystemExit(main())

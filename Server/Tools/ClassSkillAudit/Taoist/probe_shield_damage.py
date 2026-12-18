"""Normal paid shield and real incoming hits on two disposable roles."""
from pathlib import Path
import argparse,json,secrets,struct,sys,time,traceback
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from live_helpers import Checked,learn_owned
from probe_skills import gm,wait_for_private_players
from probe_archer_mines import jump
from probe_archer_reactive import cast,hits,auras
from probe_core import equip
from probe_pet import enter_private

def main():
    p=argparse.ArgumentParser();p.add_argument('output',type=Path);p.add_argument('--window-confirmed',action='store_true');a=p.parse_args();assert a.window_confirmed
    c=v=None;r={'success':False,'owned_roles_only':True,'gui_verified':False,'invincible':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Checked(4);v=Checked(4);r.update(defender=c.role,attacker=v.role);assert 192 not in (c.role,v.role)
        for who in (c,v):
            gm(who,'level 60');gm(who,'fullhp');gm(who,'fullmp');gm(who,'pk 3');enter_private(who);equip(who,99900003);gm(who,'additem 40103 30')
        jump(v,c.position[0]-64,c.position[1]);c.drain(5);v.drain(.1);wait_for_private_players((c,v))
        for who in (c,v):
            if 3101 in who.book:gm(who,'forgetspell 3101')
        # Legal level55 Tao weapon, +5..14 Tao, no attribute requirement.
        # Increase normal outgoing damage enough to exhaust a110 pool
        # inside25seconds; do not edit HP, damage or cooldowns.
        equip(v,99900038)
        learn_owned(c,3025,0);learn_owned(v,3028,1)
        # Baseline must hurt this exact defender before shield activation.
        mark=len(c.received);baseline=[]
        for serial in range(1,4):
            cast(v,3028,c.role,serial);v.drain(3.5);c.drain(.2)
            baseline=[h for h in hits(c.received[mark:]) if h['caster']==v.role and h['target']==c.role]
            if any(h['delta']<0 for h in baseline):break
        r['baseline_hits']=baseline;assert any(h['delta']<0 for h in baseline),'Normal fire did not hurt defender'
        gm(c,'fullhp');mark=len(c.received);c.game.send(struct.pack('<HH',33,3025));c.drain(1.5)
        shield=next(s for s in auras(c.received[mark:],c.role) if s['aura']==30250);r['shield']=shield
        started=time.monotonic();damage=[]
        for serial in range(2,8):
            at=len(c.received);cast(v,3028,c.role,serial);v.drain(3.5);c.drain(.2)
            damage += [h for h in hits(c.received[at:]) if h['caster']==v.role and h['target']==c.role]
            if any(k==117 and struct.unpack_from('<II',b,2)==(c.role,shield['instance']) for k,b in c.received[mark:]):break
        elapsed=time.monotonic()-started;r.update(shielded_hits=damage,elapsed_seconds=elapsed)
        assert damage and damage[0]['delta']==0,'First real incoming hit was not absorbed'
        assert any(h['delta']<0 for h in damage),'No actual overflow damage after pool depletion'
        assert elapsed<22,'Could not distinguish pool depletion from natural 25s expiry'
        assert any(k==117 and struct.unpack_from('<II',b,2)==(c.role,shield['instance']) for k,b in c.received[mark:]),'Depleted shield not removed'
        r['unquantified']='Exact capacity and pet penalty need deterministic counterfactual; this proves absorb, depletion and overflow only.'
        r['errors']=c.errors+v.errors;assert not r['errors'],r['errors']
        c.game.send(struct.pack('<HI',1007,0x5804));assert c.wait(1010);r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=(c.errors if c else [])+(v.errors if v else []))
    finally:
        for who in (v,c):
            if who:who.close()
        secrets.token_hex=original;a.output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':raise SystemExit(main())

"""Real NPC injury then normal book-learned Heal, self or owned ally."""
from pathlib import Path
import argparse,json,secrets,struct,sys,time,traceback
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from live_helpers import Checked,learn_book_owned
from probe_skills import gm,spawn_owned_npc,wait_for_private_players
from probe_archer_reactive import cast,hits,auras
from probe_archer_mines import jump
from probe_rogue_sacrifice import hp
from probe_core import equip,mp
from probe_pet import enter_private

def main():
    p=argparse.ArgumentParser();p.add_argument('output',type=Path);p.add_argument('--ally',action='store_true');p.add_argument('--window-confirmed',action='store_true');a=p.parse_args();assert a.window_confirmed
    c=v=None;attackers=set();r={'success':False,'ally_mode':a.ally,'owned_roles_only':True,'gui_verified':False,'hp_written_for_evidence':False}
    old=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else old(n)
    try:
        c=Checked(4);v=Checked(4) if a.ally else None;target=v or c;r.update(caster=c.role,target=target.role);assert 192 not in (c.role,target.role)
        for who in (c,v) if v else (c,):
            gm(who,'level 60');gm(who,'fullhp');gm(who,'fullmp')
            if who is not c or not v:enter_private(who)
        wait_for_private_players((c,v) if v else (c,));equip(c,99900038)
        if 3101 in c.book:gm(c,'forgetspell 3101')
        r['normal_book_learning']=learn_book_owned(c,33002,3002)
        for n in range(3):attackers.add(spawn_owned_npc(target,951))
        required_injury=180 if v else 120;until=time.monotonic()+30
        while hp(target)[1]-hp(target)[0]<required_injury and time.monotonic()<until:
            target.drain(.5)
            if v:c.drain(.05)
        r['injury_hits']=[h for h in hits(target.received) if h['caster'] in attackers and h['target']==target.role and h['delta']<0]
        assert r['injury_hits'] and hp(target)[1]-hp(target)[0]>=required_injury,'No sufficient actual owned NPC injury'
        for obj in list(attackers):gm(target,f'kill {obj}');attackers.remove(obj) # remove attackers only; never write target HP
        if v:
            # Healer stayed on its birth map while the ally alone was hurt;
            # NPC target choice must not invalidate the injury fixture.
            enter_private(c);jump(c,v.position[0]-32,v.position[1]);v.drain(.2)
            if 3101 in c.book:gm(c,'forgetspell 3101')
        r['actual_casting_rank']=c.book[3002].copy()
        control_before=hp(target);target.drain(3)
        if v:c.drain(.1)
        control_after=hp(target);r['passive_control']={'before':control_before,'after':control_after,'seconds':3,'gain':control_after[0]-control_before[0]}
        before=hp(target);mark=len(c.received);target_mark=len(target.received);before_mp=mp(c.received);cast(c,3002,target.role);c.drain(3)
        if v:v.drain(.2)
        events=target.received[target_mark:];r['actual_heals']=[h for h in hits(events) if h['caster']==c.role and h['target']==target.role and h['spell'] in (3002,30020,30022,30023)]
        r['hp_before']=before;r['hp_after']=hp(target);r['states']=auras(events,target.role)
        r['mp']={'before':before_mp,'updates':[struct.unpack_from('<i',b,2)[0] for k,b in c.received[mark:] if k==79]}
        assert r['actual_heals'],'No actual native heal notification; passive recovery is not sufficient'
        r['heal_window_gain']=r['hp_after'][0]-before[0]
        r['passive_one_tick_bound']=before[1]//75+1 # actualruntime nHpRecoveryParam75
        assert r['heal_window_gain']>r['passive_control']['gain']+r['passive_one_tick_bound'],'Observed healing did not exceed equal-duration passive recovery plus one native tick'
        assert r['hp_after'][0]>before[0] and r['hp_after'][0]<=r['hp_after'][1],'Heal did not restore real missing HP within maximum'
        assert any(value<before_mp for value in r['mp']['updates']),'No normal Heal MP debit observed'
        r['errors']=c.errors+(v.errors if v else []);assert not r['errors'],r['errors']
        c.game.send(struct.pack('<HI',1007,0x5809));assert c.wait(1010);r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=(c.errors if c else [])+(v.errors if v else []))
    finally:
        for obj in attackers:
            try:gm(v or c,f'kill {obj}')
            except Exception:pass
        for who in (v,c):
            if who:who.close()
        secrets.token_hex=old;a.output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({k:r[k] for k in ('success','caster','target','hp_before','hp_after','actual_heals','error') if k in r},ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':raise SystemExit(main())

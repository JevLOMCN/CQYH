"""Normal poison and natural lethal fire; GM is fixture/cleanup only."""
from pathlib import Path
import argparse,json,secrets,struct,sys,time,traceback
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from live_helpers import Checked,learn_owned
from probe_skills import gm,spawn_owned_npc,inventory
from probe_archer_reactive import cast,hits,auras
from probe_core import equip
from probe_pet import enter_private

def main():
    p=argparse.ArgumentParser();p.add_argument('output',type=Path);p.add_argument('--poison-skill',type=int,choices=(3004,3400),default=3004);p.add_argument('--window-confirmed',action='store_true');a=p.parse_args();assert a.window_confirmed
    c=None;fixtures=set();r={'success':False,'poison_skill':a.poison_skill,'owned_roles_only':True,'gui_verified':False,'forced_kill_used_for_evidence':False}
    old=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else old(n)
    try:
        c=Checked(4);r['role']=c.role;assert c.role!=192;gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp');enter_private(c);equip(c,99900038)
        if 3101 in c.book:gm(c,'forgetspell 3101')
        for sid in (3004,3028,3104):learn_owned(c,sid,0)
        r['hidden_poison_book_entry']=c.book.get(3400)
        gm(c,'additem 40004 1');gm(c,'additem 40103 30')
        target=spawn_owned_npc(c,5159);fixtures.add(target);witness=spawn_owned_npc(c,951);fixtures.add(witness);r.update(target=target,witness=witness)
        mark=len(c.received);before=sum(i['dur'] for i in inventory(c.received) if i['template']==40004);cast(c,a.poison_skill,target);c.drain(1.8)
        applied=[s for s in auras(c.received[mark:],target) if s['caster']==c.role];r['normal_poison_states']=applied
        r['powder']={'before':before,'after':sum(i['dur'] for i in inventory(c.received) if i['template']==40004)}
        assert r['powder']['before']-r['powder']['after']==1,'Normal poison did not consume one powder point'
        assert applied,'Normal poison did not apply an actual owned aura'
        until=time.monotonic()+25
        for serial in range(2,12):
            if target in c.dead or time.monotonic()>until:break
            cast(c,3028,target,serial);c.drain(3.5)
        c.drain(.5);events=c.received[mark:];r['hits']=hits(events);r['natural_death']=target in c.dead
        assert target in c.dead,'Low-level owned target did not die through normal attacks'
        r['explosion_hits']=[h for h in r['hits'] if h['caster']==c.role and h['spell']==31040]
        r['event_cooldown']=[s for s in auras(events,c.role) if s['aura']==31040]
        assert any(h['target']==witness and h['delta']<0 for h in r['explosion_hits']),'Natural poisoned kill did not damage nearby witness with31040'
        assert len(r['event_cooldown'])==1 and r['event_cooldown'][0]['duration']==20000,'Native20second event cooldown missing'
        first_proc_detected=time.monotonic()
        # A second genuinely poisoned kill inside the original CD must not
        # create another explosion; no .cd override or internal trigger.
        second=spawn_owned_npc(c,5159);fixtures.add(second);at=len(c.received)
        cast(c,a.poison_skill,second,30);c.drain(1.8)
        assert any(s['caster']==c.role for s in auras(c.received[at:],second)),'Second kill lacked normal owned poison'
        for serial in range(31,37):
            if second in c.dead:break
            cast(c,3028,second,serial);c.drain(3.5)
        r['second_kill']={'dead':second in c.dead,'elapsed_since_first_detected':time.monotonic()-first_proc_detected,'explosion_hits':[h for h in hits(c.received[at:]) if h['spell']==31040]}
        assert second in c.dead and r['second_kill']['elapsed_since_first_detected']<15,'Second kill did not fit safely inside20second CD'
        assert not r['second_kill']['explosion_hits'],'Second poisoned kill bypassed event cooldown'
        # Let the normal event CD end, then kill without poison. This must
        # still be ineligible even when the CD is ready.
        c.drain(max(0,first_proc_detected+21-time.monotonic()))
        third=spawn_owned_npc(c,5159);fixtures.add(third);at=len(c.received)
        for serial in range(40,47):
            if third in c.dead:break
            cast(c,3028,third,serial);c.drain(3.5)
        r['unpoisoned_kill']={'dead':third in c.dead,'explosion_hits':[h for h in hits(c.received[at:]) if h['spell']==31040]}
        assert third in c.dead and not r['unpoisoned_kill']['explosion_hits'],'Unpoisoned death triggered poison explosion'
        r['errors']=c.errors;assert not r['errors'],r['errors']
        c.game.send(struct.pack('<HI',1007,0x5807));assert c.wait(1010);r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=c.errors if c else [])
    finally:
        if c:
            for obj in fixtures:
                if obj not in c.dead:
                    try:gm(c,f'kill {obj}')
                    except Exception:pass
            c.close()
        secrets.token_hex=old;a.output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({k:r[k] for k in ('success','role','normal_poison_states','powder','natural_death','explosion_hits','error') if k in r},ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':raise SystemExit(main())

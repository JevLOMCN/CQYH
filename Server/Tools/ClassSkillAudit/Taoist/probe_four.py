"""Actual FourSymbols enemy/friend separation and authored rune states."""
from pathlib import Path
import argparse,json,secrets,struct,sys,time,traceback,re
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from live_helpers import Checked,learn_owned,learn_book_owned
from probe_skills import gm,spawn_owned_npc,wait_for_private_players
from probe_archer_reactive import hits,auras,cast
from probe_archer_mines import jump
from probe_rogue_core import point_cast,attributes
from probe_core import equip,material,mp
from probe_pet import enter_private,pets

def main():
    p=argparse.ArgumentParser();p.add_argument('output',type=Path);p.add_argument('--rune',type=int,choices=range(4),default=0);p.add_argument('--gs-log',type=Path);p.add_argument('--window-confirmed',action='store_true');a=p.parse_args();assert a.window_confirmed
    if a.rune==3:assert a.gs_log and a.gs_log.is_file(),'Rune3 requires actual current GS log for owned-role Holy damage evidence'
    def holy_trace(role):
        text=a.gs_log.read_text(encoding='utf-8',errors='replace')
        pattern=r'taoist_four_holy role=(\d+) target=(\d+) spell=(\d+) maximum=(\d+) roll=(\d+) added=(\d+) before=(-?\d+) after=(-?\d+)'
        keys=('role','target','spell','maximum','roll','added','before','after')
        return [dict(zip(keys,map(int,values))) for values in re.findall(pattern,text) if int(values[0])==role]
    c=v=None;fixtures=set();r={'success':False,'rune':a.rune,'owned_roles_only':True,'gui_verified':False,'invincible':False}
    old=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else old(n)
    try:
        c=Checked(4);v=Checked(4);r.update(owner=c.role,ally=v.role);assert 192 not in (c.role,v.role)
        for who in (c,v):gm(who,'level 60');gm(who,'fullhp');gm(who,'fullmp');enter_private(who)
        wait_for_private_players((c,v));equip(c,99900038)
        if 3101 in c.book:gm(c,'forgetspell 3101')
        if a.rune==3:learn_owned(c,3028,0)
        gm(c,'additem 40103 30')
        pet=None
        if a.rune==2:
            learn_owned(c,3019,0);point_cast(c,3019,*c.position);c.drain(2);assert len(pets(c))==1;pet=next(iter(pets(c)));r['pet']=pet;c.drain(5)
        r['normal_book_learning']=learn_book_owned(c,33020,3027)
        if a.rune:gm(c,f'equiprune 3027 {a.rune}')
        r['rank']=c.book[3027].copy()
        x,y=c.position;jump(v,x,y+(128 if a.rune==1 else 32));c.drain(.3);v.drain(.2)
        fixture_owner=v if a.rune==1 else c
        for n in range(2):fixtures.add(spawn_owned_npc(fixture_owner,951))
        c.drain(3);v.drain(.1);wait_for_private_players((c,v));center=v.position if a.rune==1 else c.position
        r['geometry']={'owner':c.position,'ally':v.position,'center':center,'enemies':{str(o):c.actors.get(o) for o in fixtures}}
        if a.rune==1:assert max(abs(c.position[i]-center[i]) for i in (0,1))>=96,'Self-outside-area fixture not outside area'
        baseline=[h for h in hits(c.received) if h['caster'] in fixtures and h['target'] in (c.role,v.role) and h['delta']<0]
        r['baseline_incoming']=baseline;assert baseline,'No real incoming damage baseline'
        before_mp=mp(c.received);before_rune=material(c);before_attr=attributes(c.received);mark=len(c.received);point_cast(c,3027,*center);c.drain(1.6);v.drain(.1)
        events=c.received[mark:];r['damage_hits']=[h for h in hits(events) if h['caster']==c.role and h['spell']==3027]
        assert all(sum(h['target']==o and h['delta']<0 for h in r['damage_hits'])==1 for o in fixtures),'Each actual enemy must be hurt exactly once'
        assert not [h for h in r['damage_hits'] if h['target'] in (c.role,v.role)],'Enemy damage scan hurt a friendly player'
        aid=30276 if a.rune==1 else 30270
        own=[s for s in auras(events,c.role) if s['aura']==aid];ally=[s for s in auras(events,v.role) if s['aura']==30270]
        r.update(self_states=own,ally_states=ally);assert len(own)==1 and len(ally)==1,'Actual owner/ally shield states missing or duplicated'
        assert abs(own[0]['duration']-(5100 if a.rune==1 else 3100))<=63 and abs(ally[0]['duration']-3100)<=63,'Wrong authored shield lifetime beyond one native16fps frame'
        assert not [s for obj in fixtures for s in auras(events,obj) if s['aura'] in (30270,30276)],'Enemy incorrectly received allied protection'
        updates=[struct.unpack_from('<i',b,2)[0] for k,b in events if k==79]
        r['resources']={'mp_before':before_mp,'mp_updates':updates,'runes_before':before_rune,'runes_after':material(c)}
        assert before_mp-50 in updates and before_rune-material(c)==1,'Actual normal root cost was not exactly50MP/one rune'
        if a.rune==2:
            r['pet_states']=[s for s in auras(events,pet) if s['aura'] in (30270,30273)]
            assert {s['aura'] for s in r['pet_states']}=={30270,30273},'Own pet did not receive both protection and20second attack/defense state'
        if a.rune==3:
            holy=[s for s in auras(events,c.role) if s['aura']==30274];r['holy_state']=holy
            r['holy_before']=before_attr.get(32,0);r['holy_after']=attributes(c.received).get(32,0)
            assert len(holy)==1 and abs(holy[0]['duration']-10100)<=63,'Actual temporary Holy state missing'
            # Ordinary ranged attacks while active, then verify the actual
            # random extra at the normal post-defense damage pipeline.
            at_fire=len(c.received);target=next(iter(fixtures))
            for serial in range(50,53):cast(c,3028,target,serial);c.drain(3);v.drain(.1)
            r['holy_fire_hits']=[h for h in hits(c.received[at_fire:]) if h['caster']==c.role and h['spell']==30280 and h['delta']<0]
            assert r['holy_fire_hits'],'No real normal attacks during Holy state'
        c.drain(.9);v.drain(.1);at=len(c.received);err=len(c.errors);resources=material(c);point_cast(c,3027,*center,2);c.drain(.5);v.drain(.1)
        r['cooldown_errors']=c.errors[err:];assert c.errors[err:]==['Game returned error 1306'] and material(c)==resources
        assert not [h for h in hits(c.received[at:]) if h['spell']==3027],'Rejected cooldown request produced new damage'
        c.drain(4);v.drain(.1)
        r['protected_incoming']=[h for h in hits(c.received[mark:]) if h['caster'] in fixtures and h['target'] in (c.role,v.role) and h['delta']==0]
        assert r['protected_incoming'],'No actual incoming hit absorbed by allied shield'
        assert any(k==117 and struct.unpack_from('<II',b,2)==(c.role,own[0]['instance']) for k,b in c.received[mark:]),'Owner shield did not naturally expire'
        if a.rune==2:
            c.drain(20)
            boost=next(s for s in r['pet_states'] if s['aura']==30273)
            assert any(k==117 and struct.unpack_from('<II',b,2)==(pet,boost['instance']) for k,b in c.received[mark:]),'Pet stat state did not naturally expire'
        if a.rune==3:
            c.drain(5);trace=holy_trace(c.role);r['holy_trace']=trace
            assert trace and all(x['maximum']==7 and 0<=x['roll']<=7 and x['after']-x['before']==x['added'] for x in trace),'Invalid or missing actual Holy damage trace'
            assert any(x['added']>0 for x in trace),'No positive natural Holy roll observed'
            assert any(k==117 and struct.unpack_from('<II',b,2)==(c.role,holy[0]['instance']) for k,b in c.received[mark:]),'Holy aura did not naturally expire'
            # After expiry even zero-roll trace must stop deterministically.
            count=len(trace);fresh=spawn_owned_npc(c,951);fixtures.add(fresh);cast(c,3028,fresh,60);c.drain(3.5)
            r['holy_trace_after_expiry']=holy_trace(c.role);assert len(r['holy_trace_after_expiry'])==count,'Expired Holy state still modified damage'
        r['errors']=[e for e in c.errors+v.errors if e not in ('Game returned error 9473','Game returned error 1306')];assert not r['errors'],r['errors']
        c.game.send(struct.pack('<HI',1007,0x5808));assert c.wait(1010);r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=(c.errors if c else [])+(v.errors if v else []))
    finally:
        if c:
            for obj in fixtures:
                if obj not in c.dead:
                    try:gm(c,f'kill {obj}')
                    except Exception:pass
        for who in (v,c):
            if who:who.close()
        secrets.token_hex=old;a.output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({k:r[k] for k in ('success','rune','owner','damage_hits','error') if k in r},ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':raise SystemExit(main())

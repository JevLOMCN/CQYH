"""Normal WS rune acceptance; run only by the explicitly assigned window holder."""
from pathlib import Path
import argparse,hashlib,json,secrets,struct,sys,time,traceback
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent));sys.path.insert(0,str(HERE.parent/'Taoist'))
from live_helpers import Checked,learn_owned
from probe_skills import gm,wait_for_private_players
from probe_core import equip
from probe_pet import enter_private
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import attributes,removed
from native_config import read_table


def pump(players,seconds):
    end=time.monotonic()+seconds
    while time.monotonic()<end:
        for p in players:p.drain(min(.1,max(.01,end-time.monotonic())))


def main():
    p=argparse.ArgumentParser();p.add_argument('output',type=Path)
    p.add_argument('--rune',type=int,choices=(1,2,3),required=True)
    p.add_argument('--gs-sha256',required=True);p.add_argument('--window-confirmed',action='store_true')
    a=p.parse_args();assert a.window_confirmed,'No explicit runtime window'
    gs=Path('D:/1.05/server-runtime-ws/bin/gameserver/gameserver64_d.exe')
    actual=hashlib.sha256(gs.read_bytes()).hexdigest()
    assert actual.lower()==a.gs_sha256.lower(),'Wrong deployed GS; no connections made'
    r=dict(success=False,rune=a.rune,gs_sha256=actual,owned_roles_only=True,gui_verified=False,
           ws_verified=False,direct_hp_modification=False,gm_triggered_effect=False)
    c=v=None;old=secrets.token_hex
    secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else old(n)
    try:
        c=Checked(1);v=Checked(0);players=(c,v);r.update(caster=c.role,victim=v.role)
        assert 192 not in (c.role,v.role)
        for who in players:
            gm(who,'level 60');gm(who,'fullhp');gm(who,'fullmp');gm(who,'pk 3');enter_private(who)
        equip(c,99900003);skill={1:2531,2:2533,3:2537}[a.rune]
        learn_owned(c,2558,0);learn_owned(c,skill,0)
        # Rune item identity can be repaired independently between deployments.
        # Use acknowledged temporary selection for this effect-only fixture;
        # do not claim normal equipment/save acceptance from this preparation.
        rh,rr,_=read_table('D:/1.05/server-runtime-ws/bin/commonconfig/setting/rune.txt')
        mapping=[dict(zip(rh,row)) for row in rr if len(row)>rh.index('RuneSlot')
                 and row[rh.index('SpellID')]=='2558' and row[rh.index('RuneSlot')]==str(a.rune)]
        gm(c,f'equiprune 2558 {a.rune}')
        assert c.book.get(2558,{}).get('rune')==a.rune,'No actual WS101 rune acknowledgement'
        r['rune_equipment']=dict(temporary_gm_fixture=True,ws101_acknowledged=True,
                                physical_item_mapping_missing=not bool(mapping),
                                observed_native_rune_ids=[int(row['RuneID']) for row in mapping],
                                physical_equipment_exercised=False,persistence_verified=False)
        # Normal movement to distinct nearby tiles, preserving original collision.
        v.game.send(struct.pack('<HHH',17,v.position[1],v.position[0]+64));pump(players,9)
        wait_for_private_players(players)
        assert c.role in v.actors and v.role in c.actors,'No mutual actual visibility'
        assert max(abs(c.position[i]-v.position[i]) for i in (0,1))<=160,'Fixture out of normal spell range'
        r['book']=c.book[2558].copy();assert r['book']['rune']==a.rune
        r['before_caster_attributes']=attributes(c.received);r['before_target_attributes']=attributes(v.received)
        visuals={1:(25512,25513,25514),2:(25518,25519,25520),3:(25515,25516,25517)}[a.rune]
        r['casts']=[]
        for n in range(1,5):
            # Preserve native cast/hard-time/CD. Lightning rejected2.2s repeats
            # with1281 after a valid first hit; allow a full normal idle gap.
            mark=len(c.received);err=len(c.errors);cast(c,skill,v.role,n);pump(players,5)
            entry=dict(index=n,hits=[h for h in hits(c.received[mark:]) if h['caster']==c.role and h['target']==v.role],
                       states=auras(c.received[mark:],c.role),errors=c.errors[err:])
            r['casts'].append(entry);assert not entry['errors'],entry['errors']
            assert entry['hits'],'No actual normal hit-resolution packet'
            # Element counters are on completed use, not per-target damage.
            # Preserve legitimate zero-damage/missed setup casts; fire/ice's
            # actual fourth hit must still hurt before their effect can pass.
            if n==4 and a.rune in (1,3):
                assert any(h['delta']<0 for h in entry['hits']),'Fourth elemental cast did not hurt target; natural miss/mitigation needs a fresh ordinary cycle'
            if n<4:assert any(s['aura']==visuals[n-1] for s in entry['states']),'Natural rune layer missing'
            if n==3:
                r['effect_caster_cursor']=len(c.received);r['effect_target_cursor']=len(v.received)
        start=r['effect_caster_cursor'];vt=r['effect_target_cursor']
        assert any(h['delta']<0 for entry in r['casts'] for h in entry['hits']),'No true damage in the normal cast sequence'
        r['zero_damage_setup_casts']=[entry['index'] for entry in r['casts'][:3] if not any(h['delta']<0 for h in entry['hits'])]
        target=c if a.rune==2 else v;aid={1:25521,2:25525,3:25533}[a.rune]
        effect=next(s for s in auras(c.received[start:],target.role) if s['aura']==aid)
        r['effect_state']=effect;assert effect['caster']==c.role
        assert effect['duration']==(1500 if a.rune==3 else 10000),'Wrong actual duration'
        # No further attacks, GM healing, stat changes, forced expiry or CD reset.
        pump(players,11)
        r['caster_attribute_changes']=[dict(attr=b[2],value=struct.unpack_from('<i',b,3)[0]) for k,b in c.received[start:] if k==77]
        r['target_attribute_changes']=[dict(attr=b[2],value=struct.unpack_from('<i',b,3)[0]) for k,b in v.received[vt:] if k==77]
        assert removed(c.received[start:],target.role,effect['instance']),'Natural effect removal missing'
        if a.rune==1:
            r['burn_ticks']=[dict(delta=struct.unpack_from('<i',b,16)[0],packet=b.hex()) for k,b in c.received[start:]
                if k==119 and len(b)>=20 and struct.unpack_from('<HII',b,6)==(25521,c.role,v.role)]
            assert sum(t['delta']<0 for t in r['burn_ticks'])>=3,'No repeated real HP burn damage'
            quiet=len(c.received);pump(players,3)
            assert not [b for k,b in c.received[quiet:] if k==119 and struct.unpack_from('<HII',b,6)==(25521,c.role,v.role)],'Burn continued after expiry'
        else:
            changes=r['caster_attribute_changes'] if a.rune==2 else r['target_attribute_changes']
            baseline=r['before_caster_attributes'] if a.rune==2 else r['before_target_attributes']
            for attr in ((9,) if a.rune==2 else (18,19)):
                values=[d['value'] for d in changes if d['attr']==attr]
                assert values and max(values)>baseline[attr],('No actual attribute change',attr,values,baseline)
                if a.rune==2:assert max(values)==baseline[attr]+10,'Lightning maxmagic not exactly+10'
                assert values[-1]==baseline[attr],('No natural attribute rollback',attr,values,baseline)
        r['errors']=c.errors+v.errors;assert not r['errors'],r['errors']
        for who in players:
            who.game.send(struct.pack('<HI',1007,0x5810+a.rune));assert who.wait(1010),'Connection lost'
        r['success']=r['ws_verified']=True
    except Exception as exc:
        r.update(error=str(exc),traceback=traceback.format_exc())
        r['recent_packets']=[dict(role=who.role,id=k,hex=b.hex()) for who in (c,v) if who for k,b in who.received[-160:] if k in (77,79,97,101,116,117,118,119)]
    finally:
        for who in (v,c):
            if who:who.close()
        secrets.token_hex=old;a.output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf8')
    print(json.dumps({k:r[k] for k in ('success','ws_verified','rune','caster','victim','error') if k in r}));return 0 if r['success'] else 1


if __name__=='__main__':raise SystemExit(main())

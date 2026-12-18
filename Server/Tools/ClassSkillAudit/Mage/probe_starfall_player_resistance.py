"""Prepare/run one ordinary two-caster player-resistance sample in an assigned WS window.

No automatic retries, no CD resets, no GM effect/damage calls. This module has
only been py_compiled by its author; running it requires the current holder.
"""
from pathlib import Path
import argparse,hashlib,json,secrets,struct,sys,time,traceback
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent));sys.path.insert(0,str(HERE.parent/'Taoist'))
sys.path.insert(0,str(HERE.parent/'MageLive'))
from live_helpers import Checked,learn_owned,equip_owned_weapon_rune
from probe_skills import gm,inventory,wait_for_private_players
from probe_core import equip
from probe_pet import enter_private
from probe_archer_mines import jump
from probe_rogue_core import point_cast,attributes
from fixtures import combat_landing
from native_config import read_table

RUNTIME=Path('D:/1.05/server-runtime-ws')
SETTING=RUNTIME/'bin/commonconfig/setting'


def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()


def rows(name):
    h,rs,_=read_table(SETTING/name)
    return [dict(zip(h,r)) for r in rs if len(r)==len(h)]


def contract():
    root=next(r for r in rows('spell.txt') if r.get('SpellCommonAttribute.ID')=='2559' and r.get('SpellCommonAttribute.RuneSlotID')=='3')
    child=next(r for r in rows('spell.txt') if r.get('SpellCommonAttribute.ID')=='25592' and r.get('SpellCommonAttribute.RuneSlotID')=='0')
    var=next(r for r in rows('spell_var.txt') if r.get('ID')=='2559' and r.get('RuneSlotID')=='3' and r.get('Level')=='0')
    x={var['Variable'+str(i)]:int(var['Value'+str(i)]) for i in range(1,13) if var.get('Variable'+str(i))}
    field=next(r for r in rows('missile.txt') if r.get('ID')=='25595')
    aura=next(r for r in rows('aura.txt') if r.get('TemplateID')=='25590')
    # This one-pair model is deliberately bounded to the inspected vanilla path.
    for key in ('EffectValue','EffectValueMax','DefaultValue','DefaultValueMax','IgnoreDefense'):
        assert int(child['SpellCommonAttribute.'+key] or 0)==0,('Unmodelled child property',key)
    assert int(child['SpellCommonAttribute.AttackType'])==2
    assert x['X2']>0 and x['X4']>0
    assert int(aura['Duration'])==2000
    cpp=HERE.parents[3]/'Server/NewServer/src/gameworld/object/mage_skills.cpp'
    text=cpp.read_text(encoding='utf-8-sig')
    assert '8000-1000*std::clamp(bullet->GetSpellLevel(),0,3)' in text,'Resistance implementation changed; re-audit'
    assert 'attack*p.m_nX[3]/p.m_nX[1]' in text,'Player coefficient implementation changed; re-audit'
    return dict(x=x,rank=0,rune=3,player_resist_rate=8000,resist_duration_ms=2000,
        prepare_ms=int(root['SpellCommonAttribute.PrepareTimeMin']),ex_ms=int(root['SpellCommonAttribute.ExCastTime1']),
        field={k:field[k] for k in ('ID','LifeTime','Delay','Interval','OnTimeupID')},
        child_attack_type=2,cpp_sha256=sha(cpp),
        table_sha256={n:sha(SETTING/n) for n in ('spell.txt','spell_var.txt','missile.txt','aura.txt','rune.txt')})


class Timed(Checked):
    def __init__(self):
        self.timeline=[]
        super().__init__(1)
    def track(self,k,p):
        if k in (77,79,93,94,95,96,97,98,99,101,116,117,118,119,123,124):
            self.timeline.append((time.monotonic(),k,bytes(p)))
        super().track(k,p)


def pump_until(players,deadline):
    while time.monotonic()<deadline:
        for c in players:
            remaining=deadline-time.monotonic()
            if remaining<=0:return
            c.drain(min(.02,remaining))


def bare(c):
    for item in [i for i in inventory(c.received) if i['container']==0]:
        used={i['slot'] for i in inventory(c.received) if i['container']==1}
        free=next(i for i in range(40) if i not in used)
        mark=len(c.received)
        c.game.send(struct.pack('<HBBBB',44,0,item['slot'],1,free));c.drain(.6)
        assert any(k==129 for k,p in c.received[mark:]),'Normal unequip failed'
    assert not [i for i in inventory(c.received) if i['container']==0],'Target not naked'


def active_auras(c):
    active={}
    for t,k,p in c.timeline:
        if k==116 and len(p)>=20 and struct.unpack_from('<I',p,2)[0]==c.role:
            ident,inst=struct.unpack_from('<HI',p,6);active[inst]=ident
        elif k==117 and len(p)>=10 and struct.unpack_from('<I',p,2)[0]==c.role:
            active.pop(struct.unpack_from('<I',p,6)[0],None)
    return active


def decode_hit(t,p,t0):
    return dict(t=t-t0,caster=struct.unpack_from('<I',p,2)[0],spell=struct.unpack_from('<H',p,6)[0],
        target=struct.unpack_from('<I',p,13)[0],delta=struct.unpack_from('<i',p,17)[0],
        flags=struct.unpack_from('<H',p,25)[0],packet=p.hex())


def decode_state(t,p,t0):
    return dict(t=t-t0,target=struct.unpack_from('<I',p,2)[0],aura=struct.unpack_from('<H',p,6)[0],
        instance=struct.unpack_from('<I',p,8)[0],caster=struct.unpack_from('<I',p,12)[0],
        duration=struct.unpack_from('<I',p,16)[0],packet=p.hex())


def damage_sets(stats,target,config):
    # Native magic uses nParamE=max-min+1, then Random(0,nParamE+1).
    # Therefore max+1 is a real upper endpoint, not a guessed tolerance.
    low,high=stats[8],stats[9]+1
    assert 0<=low<=high and high-low<=10000,'Unbounded magic roll range'
    assert target[4]==0 and 0<=target[5]<=10000,'Probe requires naked zero minimum magic defense'
    assert all(stats.get(k,0)==0 for k in (23,24,34,35)), 'Non-vanilla caster modifiers'
    assert all(target.get(k,0)==0 for k in (24,26,34,35)), 'Non-vanilla target modifiers'
    x=config['x'];normal=set();resisted=set();wrong_npc=set();wrong_npc_resisted=set()
    for attack in range(low,high+1):
        npc=x['X1']+attack*x['X2']//10000
        player=x['X3']+max(0,npc-x['X1'])*x['X4']//x['X2']
        for defense in range(0,target[5]+1):
            normal.add(max(player-defense,0))
            resisted.add(max(player*config['player_resist_rate']//10000-defense,0))
            wrong_npc.add(max(npc-defense,0))
            wrong_npc_resisted.add(max(npc*config['player_resist_rate']//10000-defense,0))
    return dict(player_unresisted=sorted(normal),player_resisted=sorted(resisted),
        wrong_npc_unresisted=sorted(wrong_npc),wrong_npc_resisted=sorted(wrong_npc_resisted),
        attack_roll_range=[low,high],defense_roll_range=[0,target[5]])


def main():
    parser=argparse.ArgumentParser();parser.add_argument('output',type=Path)
    parser.add_argument('--window-confirmed',action='store_true');parser.add_argument('--gs-sha256',required=True)
    args=parser.parse_args();assert args.window_confirmed,'Current WS holder only'
    actors=[];r=dict(success=False,ws_verified=False,gui_verified=False,prepared_only=False,
        owned_roles_only=True,no_cd_reset=True,no_gm_effect_trigger=True,rate_exact_identification=False,
        scope='One natural two-caster pair; rank0 20percent compatibility and player formula discrimination, not unique internal-roll identification')
    old=secrets.token_hex
    secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else old(n)
    t0=None
    try:
        r['gs_sha256']=sha(RUNTIME/'bin/gameserver/gameserver64_d.exe')
        assert r['gs_sha256'].lower()==args.gs_sha256.lower(),'Wrong actual GS; no connections made'
        r['contract']=config=contract()
        for _ in range(3):actors.append(Timed())
        first,second,victim=actors
        assert len({a.role for a in actors})==3 and all(a.role!=192 for a in actors)
        r['roles']=dict(first=first.role,second=second.role,victim=victim.role)
        for a in actors:
            gm(a,'level 60');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3');enter_private(a);bare(a)
            # Isolate only the skill under test; no elemental/timed-attribute procs.
            for sid in (2558,2738,2741):
                if sid in a.book:gm(a,f'forgetspell {sid}')
        r['physical_runes']=[]
        for a in (first,second):
            equip(a,99900003);learn_owned(a,2559,0)
            r['physical_runes'].append(equip_owned_weapon_rune(a,2559,3))
            assert a.book[2559]=={'rune':3,'level':0},a.book[2559]
        center,phx=combat_landing(victim,radius=2);r['floor']=phx
        desired=( (center[0]-64,center[1]), (center[0]+64,center[1]), center )
        for a,position in zip(actors,desired):jump(a,*position)
        pump_until(actors,time.monotonic()+9);wait_for_private_players(actors)
        assert all(a.position==p for a,p in zip(actors,desired)),'Authoritative positions moved; no spells sent'
        assert all(len({b.role for b in actors}-{a.role}-set(a.actors))==0 for a in actors),'Missing mutual visibility'
        r['positions']={str(a.role):a.position for a in actors}
        snapshots=[attributes(a.received) for a in actors]
        r['attributes']={str(a.role):s for a,s in zip(actors,snapshots)}
        assert all(snapshots[0][i]==snapshots[1][i] for i in (8,9)),'Mages have different magic ranges'
        assert not active_auras(victim),('Target has an unrelated active state',active_auras(victim))
        r['legal_damage']=damage_sets(snapshots[0],snapshots[2],config)
        # Request exactly once from each caster; no normal attack or second use.
        t0=time.monotonic();r['requests']=[dict(caster=first.role,skill=2559,t=0,serial=1)]
        point_cast(first,2559,*victim.position,serial=1)
        pump_until(actors,t0+.85)
        r['first_resist_active_before_second_request']=25590 in active_auras(victim).values()
        sent_second=time.monotonic()
        r['requests'].append(dict(caster=second.role,skill=2559,t=sent_second-t0,serial=1))
        point_cast(second,2559,*victim.position,serial=1)
        pump_until(actors,sent_second+5)
        timeline=[(t,k,p) for t,k,p in victim.timeline if t>=t0]
        r['target_packets']=[dict(t=t-t0,id=k,hex=p.hex()) for t,k,p in timeline]
        r['hits']=[decode_hit(t,p,t0) for t,k,p in timeline if k==97 and len(p)==28
            and struct.unpack_from('<I',p,13)[0]==victim.role and struct.unpack_from('<H',p,6)[0]==25592
            and struct.unpack_from('<I',p,2)[0] in (first.role,second.role)]
        r['resist_states']=[decode_state(t,p,t0) for t,k,p in timeline if k==116 and len(p)>=20
            and struct.unpack_from('<I',p,2)[0]==victim.role and struct.unpack_from('<H',p,6)[0]==25590]
        r['removed_instances']=[dict(t=t-t0,instance=struct.unpack_from('<I',p,6)[0]) for t,k,p in timeline
            if k==117 and struct.unpack_from('<I',p,2)[0]==victim.role]
        r['fields']=[dict(owner=a.role,t=t-t0,template=struct.unpack_from('<H',p,12)[0],packet=p.hex())
            for a in (first,second) for t,k,p in a.timeline if t>=t0 and k==123 and len(p)==30
            and struct.unpack_from('<I',p,8)[0]==a.role]
        assert .7<=sent_second-t0<=1.0,'Request gap missed specified window'
        assert len(r['fields'])==2 and all(f['template']==25595 for f in r['fields']),'Missing two real fixed-lightning fields'
        by_caster=[[h for h in r['hits'] if h['caster']==a.role] for a in (first,second)]
        assert all(len(h)==1 for h in by_caster),'Not one real pulse per caster'
        h1,h2=by_caster[0][0],by_caster[1][0]
        assert h1['delta']<0 and h2['delta']<0,'Natural missed/zero-damage sample; preserve and use a fresh ordinary pair'
        assert not (h1['flags']&0x400 or h2['flags']&0x400),'Natural crit sample is not used for this vanilla formula check'
        r['impact_gap_seconds']=h2['t']-h1['t']
        assert 0<r['impact_gap_seconds']<2,'Second real impact outside2second window'
        first_states=[s for s in r['resist_states'] if s['caster']==first.role and s['duration']==2000]
        assert first_states and r['first_resist_active_before_second_request'],'No first-caster2second resist before second request'
        assert all(any(q['instance']==s['instance'] for q in r['removed_instances']) for s in r['resist_states']), 'Resist did not naturally remove/replace'
        r['observed_damage']=[-h1['delta'],-h2['delta']]
        legal=r['legal_damage'];d1,d2=r['observed_damage']
        assert d1 in legal['player_unresisted'] and d1 not in legal['wrong_npc_unresisted'],'First hit does not distinguish correct player formula'
        assert d2 in legal['player_resisted'],'Second hit incompatible with source-traced20percent player calculation'
        assert d2 not in legal['player_unresisted'] and d2 not in legal['wrong_npc_resisted'], 'Single sample overlaps an alternative formula; insufficient quantitative evidence'
        assert all(attributes(a.received)[i]==s[i] for a,s in zip(actors,snapshots) for i in (8,9)), 'Magic changed during pair'
        assert all(attributes(victim.received)[i]==snapshots[2][i] for i in (4,5)), 'Magic defense changed during pair'
        r['errors']=[e for a in actors for e in a.errors];assert not r['errors'],r['errors']
        for a in actors:
            a.game.send(struct.pack('<HI',1007,0x5920));assert a.wait(1010),'Connection lost'
        r.update(success=True,ws_verified=True,player_formula_compatibility=True,resistance_compatibility=True)
    except Exception as exc:
        r.update(error=str(exc),traceback=traceback.format_exc())
        r['recent_packets']=[dict(role=a.role,t=t-(t0 or t),id=k,hex=p.hex()) for a in actors for t,k,p in a.timeline[-120:]]
    finally:
        for a in reversed(actors):a.close()
        secrets.token_hex=old;args.output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf8')
    print(json.dumps({k:r[k] for k in ('success','ws_verified','roles','observed_damage','impact_gap_seconds','error') if k in r}));return 0 if r['success'] else 1


if __name__=='__main__':raise SystemExit(main())

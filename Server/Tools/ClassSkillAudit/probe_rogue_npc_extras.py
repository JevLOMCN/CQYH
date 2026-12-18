"""Real Slaughter burst ownership and Judgment against evasive ordinary NPCs."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory,spawn_owned_npc
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import attributes
def main():
    out=Path(sys.argv[1]);mode=sys.argv[2];c=None;fixtures=set()
    r={'success':False,'mode':mode,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(2);r['role']=c.role;gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp')
        w=next(i for i in inventory(c.received) if i['template']==89900002)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        gm(c,f'equiprune {1534 if mode=="judgment" else 1531} 1')
        at=len(c.received);gm(c,'jump sncs1');assert any(k==41 for k,p in c.received[at:]) or c.wait(41)
        c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5)
        assert not {o for o in c.actors if o>>28==0}-{c.role},'Foreign role'
        if mode=='judgment':
            r['accuracy']=attributes(c.received)[20];r['npc_template']=951;r['npc_agility']=20
            assert r['accuracy']<20,'Fixture is not more evasive than caster accuracy'
            r['samples']=[]
            for n in range(30):
                target=spawn_owned_npc(c,951);fixtures.add(target)
                jump(c,*c.actors[target]);c.drain(.1);at=len(c.received)
                cast(c,1530,target,n+1);c.drain(1.6)
                actual=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['target']==target and h['spell']==1530]
                states=auras(c.received[at:],c.role)
                r['samples'].append({'target':target,'hits':actual,'states':states,'owner_position':c.position,'target_position':c.actors.get(target)})
                assert len(actual)==1 and actual[0]['delta']<0,'Judgment failed guaranteed hit against ordinary20agilityNPC'
                if target not in c.dead:gm(c,f'kill {target}')
                fixtures.discard(target)
                if n%5==0:out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
            assert any(a['aura']==15340 for sample in r['samples'] for a in sample['states']),'No natural Bloodthirst proc with real cue'
            damage=[-sample['hits'][0]['delta'] for sample in r['samples']]
            r['damage_range']=[min(damage),max(damage)];assert max(damage)-min(damage)>=20,'Judgment fixed extra damage absent'
        else:
            # Use small45HP/zero-defense grass NPCs. The former large5218
            # collision radius and wandering cannot prove a3x3 neighbor hit.
            pair=None
            for _ in range(8):
                obj=spawn_owned_npc(c,5263);fixtures.add(obj);c.drain(.05)
                pair=next(((a,b) for a in fixtures for b in fixtures if a<b and max(abs(x-y) for x,y in zip(c.actors[a],c.actors[b]))<=32),None)
                if pair:break
            assert pair,'No adjacent small-NPC fixture pair'
            first,second=pair;r['targets']=[first,second];r['positions']=[c.actors[first],c.actors[second]]
            # Keep the neighbor engaged through an actual attack, so it does
            # not wander out of the area while the main target is being killed.
            jump(c,*c.actors[second]);c.drain(.1)
            prep=len(c.received);cast(c,1530,second,1);c.drain(1.6)
            r['neighbor_preparation_hits']=[h for h in hits(c.received[prep:]) if h['caster']==c.role and h['target']==second and h['delta']<0]
            assert r['neighbor_preparation_hits'],'Neighbor was not actually engaged'
            assert second not in c.dead,'Neighbor died during preparation'
            if mode=='crit':cast(c,1538,c.role,1);c.drain(1.6)
            at=len(c.received);r['attacks']=[]
            for n in range(20):
                if max(abs(a-b) for a,b in zip(c.position,c.actors[first]))>32:jump(c,*c.actors[first]);c.drain(.1)
                cast(c,1930 if mode=='crit' else 1530,first,n*2+2);c.drain(1.6)
                r['attacks'].append({'owner_position':c.position,'target_positions':[c.actors.get(first),c.actors.get(second)],'first_dead':first in c.dead})
                if first in c.dead:break
                if mode=='crit':
                    assert second not in c.dead,'Charge target died before Slaughter kill'
                    cast(c,1530,second,n*2+3);c.drain(1.6)
            else:raise AssertionError('No real Slaughter killing blow')
            r['hits']=hits(c.received[at:]);burst=15312 if mode=='crit' else 15311
            primary=1930 if mode=='crit' else 1530
            assert any(h['caster']==c.role and h['target']==first and h['spell']==primary and h['delta']<0 for h in r['hits']),'Missing real primary killing attack'
            actual=[h for h in r['hits'] if h['caster']==c.role and h['target']==second and h['spell']==burst]
            r['burst_hits']=actual;assert actual,'Slaughter did not affect legal neighbor around corpse'
            if mode=='crit':assert any(h['delta']<0 for h in actual),'Defense-bypassing Critical burst did not damage'
        r['errors']=c.errors;assert not c.errors,c.errors;r['success']=True
    except Exception as exc:
        r.update(error=str(exc),traceback=traceback.format_exc())
        if c:r['errors']=c.errors;r['recent']=[{'id':k,'hex':p.hex()} for k,p in c.received[-70:] if k in (55,78,94,96,97,101,116,117)]
    finally:
        if c:
            for target in fixtures:
                if target not in c.dead:
                    try:gm(c,f'kill {target}')
                    except Exception:pass
            c.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

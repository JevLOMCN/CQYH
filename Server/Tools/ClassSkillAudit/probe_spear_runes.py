"""Real extra rune states, rollback, field damage and lightning subspell."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory,spawn_owned_npc
from probe_archer_reactive import cast,auras,hits
from probe_archer_mines import jump,missiles
from probe_rogue_core import attributes,removed

def main():
    out=Path(sys.argv[1]);mode=sys.argv[2];c=v=None;fixtures=set()
    r={'success':False,'mode':mode,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(5);r['role']=c.role;gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp');gm(c,'pk 3')
        w=next(i for i in inventory(c.received) if i['template']==99900100)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        if mode in ('wind','chaos','dragon-tear'):
            v=Tracked(0);r['victim']=v.role;gm(v,'level 59');gm(v,'fullhp');gm(v,'pk 3')
            sid,rune={'wind':(1204,2),'chaos':(1210,2),'dragon-tear':(1208,1)}[mode];gm(c,f'equiprune {sid} {rune}')
            jump(c,29328,16688);jump(v,29328,16592 if mode=='chaos' else 16656);c.drain(9);v.drain(.1)
            assert not {o for a in (c,v) for o in a.actors if o>>28==0}-{c.role,v.role},'Foreign role'
            if mode=='chaos':cast(c,1206,c.role);c.drain(1.5)
            baseline=attributes(c.received if mode=='wind' else v.received);at=len(c.received)
            if mode!='wind':c.game.send(struct.pack('<HH',33,sid));c.drain(1);cast(c,1200,v.role,2)
            else:cast(c,1204,v.role)
            c.drain(.8);v.drain(.05)
            aid={'wind':12045,'chaos':12103,'dragon-tear':12050}[mode];who=c if mode=='wind' else v
            state=next(a for a in auras(c.received[at:],who.role) if a['aura']==aid);r['state']=state
            if mode=='wind':
                r['speed_delta']=[attributes(c.received)[a]-baseline[a] for a in (18,19)]
                assert r['speed_delta']==[-3,-3],'Wind did not actually accelerate movement'
            elif mode=='chaos':
                r['agility_delta']=attributes(v.received)[21]-baseline[21]
                assert r['agility_delta']==-min(baseline[21],5),'Chaos target agility snapshot wrong'
            else:
                c.drain(2);r['ticks']=[p.hex() for k,p in c.received[at:] if k==119 and struct.unpack_from('<H',p,6)[0]==12050 and struct.unpack_from('<I',p,12)[0]==v.role]
                assert r['ticks'],'Dragon tearing never inflicted actual periodic HP damage'
            c.drain(6);v.drain(.05);assert removed(c.received[at:],who.role,state['instance']),'Extra rune state did not expire'
            if mode=='wind':assert all(attributes(c.received)[a]==baseline[a] for a in (18,19)),'Wind movement did not roll back'
            if mode=='chaos':assert attributes(v.received)[21]==baseline[21],'Chaos agility did not roll back'
        else:
            gm(c,'god');gm(c,'jump sncs1');c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5)
            assert not {o for o in c.actors if o>>28==0}-{c.role},'Foreign role'
            if mode=='field':
                gm(c,'equiprune 1210 1');cast(c,1206,c.role);c.drain(1.5)
                for _ in range(3):fixtures.add(spawn_owned_npc(c,951))
                target=next(iter(fixtures));at=len(c.received);c.game.send(struct.pack('<HH',33,1210));c.drain(1);cast(c,1200,target,2);c.drain(6.5)
                r['fields']=[m for m in missiles(c.received[at:],c.role) if m['template']==12100]
                r['field_hits']=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['spell']==12103 and h['target'] in fixtures and h['delta']<0]
                r['all_hits']=hits(c.received[at:]);r['positions']={str(o):c.actors.get(o) for o in fixtures};r['end_position']=c.position
                r['child_packets']=[{'id':k,'hex':p.hex()} for k,p in c.received[at:] if k in (93,94,95,96,97,123,124)]
                assert len(r['fields'])==1 and r['field_hits'],'Cloud field did not create one actual field with real damage'
                mark=len(c.received);c.drain(3)
                assert not any(h['caster']==c.role and h['spell']==12103 for h in hits(c.received[mark:])),'Expired Cloud field kept attacking'
            elif mode=='lightning':
                gm(c,'equiprune 1208 3')
                pair=None
                for _ in range(8):
                    fixtures.add(spawn_owned_npc(c,951))
                    pair=next(((a,b) for a in fixtures for b in fixtures if a<b and max(abs(x-y) for x,y in zip(c.actors[a],c.actors[b]))<=32),None)
                    if pair:break
                assert pair,'No actual neighboring NPC pair for3x3 lightning'
                target=pair[0];at=len(c.received);c.game.send(struct.pack('<HH',33,1208));c.drain(1);cast(c,1200,target,2);c.drain(2)
                r['hits']=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['target'] in fixtures]
                assert any(h['spell']==1602 and h['target']==target and h['delta']<0 for h in r['hits']),'Dragon primary attack missing'
                assert set(pair)<={h['target'] for h in r['hits'] if h['spell']==12080 and h['delta']<0},'Lightning subspell failed actual neighboring area damage'
            else:
                rune=1 if mode=='bleed' else 2;gm(c,f'equiprune 1203 {rune}')
                at=len(c.received);c.game.send(struct.pack('<HH',33,1203));c.drain(1)
                aid=12032 if rune==1 else 12033
                for serial in range(1,81):
                    target=spawn_owned_npc(c,951);fixtures.add(target);pos=c.actors[target];jump(c,pos[0],pos[1]+32);c.drain(.1)
                    cast(c,1200,target,serial);c.drain(1.4)
                    if any(a['aura']==aid for a in auras(c.received[at:],target)):break
                    assert target not in c.dead,'Owned fixture died before natural rune state'
                    gm(c,f'kill {target}');fixtures.discard(target)
                r['attempts']=serial;r['sweep_hits']=hits(c.received[at:]);r['states']=auras(c.received[at:],target);state=next(a for a in r['states'] if a['aura']==aid)
                if mode=='bleed':
                    c.drain(1.3);r['ticks']=[p.hex() for k,p in c.received[at:] if k==119 and struct.unpack_from('<H',p,6)[0]==aid and struct.unpack_from('<i',p,16)[0]<0]
                    assert r['ticks'],'Sweep bleed did not cause real HP damage'
                c.drain(6);assert removed(c.received[at:],target,state['instance']),'Sweep extra state did not expire'
        c.game.send(struct.pack('<HI',1007,0x5782));assert c.wait(1010),'Extra rune disconnected role'
        r['errors']=c.errors+(v.errors if v else []);assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=(c.errors if c else [])+(v.errors if v else []))
    finally:
        if c:
            for obj in fixtures:
                if obj not in c.dead:
                    try:gm(c,f'kill {obj}')
                    except Exception:pass
        for a in (v,c):
            if a:a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

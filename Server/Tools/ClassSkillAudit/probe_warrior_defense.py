"""Actual timed Ward stats/slow immunity and Bell charges/reflect/refund."""
from pathlib import Path
import json,secrets,struct,sys,time,traceback
from probe_skills import Tracked,gm,inventory,spawn_owned_npc,wait_for_private_players
from probe_archer_reactive import cast,auras,hits
from probe_archer_mines import jump
from probe_rogue_core import attributes,removed
from probe_rogue_sacrifice import hp
from catalog import rows

def soul(events,owner,state):
    count=state['stacks']
    for k,p in events:
        if k==118 and struct.unpack_from('<I',p,2)[0]==owner and struct.unpack_from('<I',p,8)[0]==state['instance']:count=p[12]
        elif k==117 and struct.unpack_from('<II',p,2)==(owner,state['instance']):count=0
    return count

def main():
    out=Path(sys.argv[1]);mode=sys.argv[2];rune=int(sys.argv[3]) if len(sys.argv)>3 else 0;actors=[];fixtures=set();c=v=None
    r={'success':False,'mode':mode,'rune':rune,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    def prepare(job,level):
        a=Tracked(job);actors.append(a);gm(a,f'level {level}');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3')
        template={0:99900002,5:99900100,6:99900199}[job]
        if not any(i['template']==template and i['container']!=0 for i in inventory(a.received)):gm(a,f'additem {template} 1')
        item=next(i for i in inventory(a.received) if i['template']==template and i['container']!=0)
        a.game.send(struct.pack('<HBBBB',44,item['container'],item['slot'],0,0));assert a.wait(129),'Weapon preparation rejected'
        assert attributes(a.received)[16]>100,'Actual level/HP cap was not prepared';return a
    try:
        c=prepare(0,60);r['role']=c.role;skill=1046 if mode.startswith('ward') else 1047
        if mode=='bell-expiry':rune=1;r['rune']=1
        gm(c,f'equiprune {skill} {rune}')
        if mode in ('ward-slow','bell','bell-magic'):
            v=prepare(6 if mode=='bell-magic' else 5,59);r['attacker']=v.role
            if mode=='ward-slow':gm(v,'equiprune 1218 1')
            jump(c,29328,16688);jump(v,29328,16592 if mode=='bell-magic' else 16656);c.drain(9);v.drain(.1)
            assert c.scene==v.scene and v.role in c.actors,'Combat actors not actually visible together'
        else:
            gm(c,'jump sncs1');c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5)
        r['visibility_wait_seconds']=wait_for_private_players(actors)
        baseline=attributes(c.received)
        if mode=='ward-slow':cast(v,1206,v.role);v.drain(1.5);c.drain(.1)
        at=len(c.received);started=time.monotonic();cast(c,skill,c.role);c.drain(.8)
        aid=(10460 if skill==1046 else 10470)+rune
        state=next(a for a in auras(c.received[at:],c.role) if a['aura']==aid)
        state['stacks']=next(p[20] for k,p in c.received[at:] if k==116 and struct.unpack_from('<I',p,8)[0]==state['instance']);r['state']=state
        if mode=='ward':
            level=next(p[5] for k,p in reversed(c.received[:at]) if k==101 and struct.unpack_from('<H',p,2)[0]==1046)
            p=next(d for d in rows('spell_var.txt') if d.get('ID')=='1046' and d.get('Level')==str(level) and d.get('RuneSlotID')==str(rune))
            params={p['Variable'+str(i)]:int(p['Value'+str(i)]) for i in range(1,13) if p.get('Variable'+str(i))}
            current=attributes(c.received);r['increments']={a:current[a]-baseline[a] for a in (2,3,4,5)}
            assert all(r['increments'][a]==params['X1'] for a in (4,5)),'Ward magic defense missing'
            assert all(r['increments'][a]==(params['X2'] if rune==1 else 0) for a in (2,3)),'Ward thickness mismatch'
            assert state['duration']==(10000 if rune==2 else 5000)
            c.drain(state['duration']/1000+1);assert removed(c.received[at:],c.role,state['instance'])
            assert all(attributes(c.received)[a]==baseline[a] for a in (2,3,4,5)),'Ward attributes failed to roll back'
        elif mode=='ward-slow':
            shot=len(c.received);began=time.monotonic();cast(v,1218,c.role);v.drain(1.3);c.drain(.1)
            r['protected_hits']=[h for h in hits(c.received[shot:]) if h['caster']==v.role and h['target']==c.role and h['spell']==1218 and h['delta']<0]
            assert r['protected_hits'],'Slow immunity also lost the actual incoming attack'
            assert not any(a['aura']==12182 for a in auras(c.received[shot:],c.role)) and all(attributes(c.received)[a]==baseline[a] for a in (18,19)),'Player slow penetrated active Ward'
            c.drain(max(0,31-(time.monotonic()-began)));v.drain(.1);assert removed(c.received[at:],c.role,state['instance'])
            shot=len(c.received);cast(v,1218,c.role,2);v.drain(1.3);c.drain(.1)
            assert any(a['aura']==12182 for a in auras(c.received[shot:],c.role)) and all(attributes(c.received)[a]>baseline[a] for a in (18,19)),'Slow immunity did not end with Ward'
        elif mode=='bell-expiry':
            assert state['stacks']==6 and state['duration']==15000
            c.drain(16);assert removed(c.received[at:],c.role,state['instance']),'Unused Bell souls did not naturally expire'
            c.drain(max(0,91-(time.monotonic()-started)));mark=len(c.received);cast(c,1047,c.role,2);c.drain(.8)
            r['recast_seconds']=time.monotonic()-started
            assert r['recast_seconds']<120 and any(a['aura']==10471 for a in auras(c.received[mark:],c.role)),'Unused six souls failed actual self/group6 cooldown refund'
        elif mode=='bell-magic':
            shot=len(c.received);cast(v,3201,c.role);v.drain(1.8);c.drain(.1)
            r['hits']=[h for h in hits(c.received[shot:]) if h['caster']==v.role and h['target']==c.role and h['delta']<0]
            assert r['hits'] and soul(c.received[at:],c.role,state)==4,'Magic attack consumed physical Bell soul or never hit'
            assert not any(h['caster']==c.role and h['spell']==10470 for h in hits(c.received[shot:])),'Bell reflected a magical attack'
        elif mode=='bell-npc':
            obj=spawn_owned_npc(c,949);fixtures.add(obj);mark=len(c.received);before=hp(c)[0];c.drain(7)
            r['hits']=[h for h in hits(c.received[mark:]) if h['caster']==obj and h['target']==c.role and h['delta']<0]
            types={int(d['SpellCommonAttribute.ID']):int(d['SpellCommonAttribute.AttackType']) for d in rows('spell.txt') if d.get('SpellCommonAttribute.ID','').isdigit() and d.get('SpellCommonAttribute.RuneSlotID')=='0'}
            physical=[h for h in r['hits'] if types.get(h['spell']) in (1,4,5)];r['physical_hits']=physical
            assert physical and hp(c)[0]<before and soul(c.received[at:],c.role,state)==max(0,4-len(physical)),'Actual physical NPC hit/one-soul consumption mismatch'
            assert not any(h['caster']==c.role and h['spell']==10470 for h in hits(c.received[mark:])),'NPC wrongly received player-only reflection'
        else:
            maximum=6 if rune==1 else 4;assert state['stacks']==maximum;r['samples']=[]
            for serial in range(1,maximum+1):
                mark=len(c.received);av=len(v.received);source=attributes(v.received);defense=attributes(c.received)
                cast(v,1200,c.role,serial);v.drain(1.4);c.drain(.1)
                actual=[h for h in hits(c.received[mark:]) if h['caster']==v.role and h['target']==c.role and h['spell']==1200 and h['delta']<0]
                reflection=[h for h in hits(c.received[mark:]) if h['caster']==c.role and h['target']==v.role and h['spell']==10470+rune and h['delta']<0]
                assert len(actual)==1 and len(reflection)==1,'Bell physical hit/real player reflection missing'
                bonus=50 if any(a['aura']==13051 for a in auras(v.received[av:],v.role)) else 0
                upper=(source[7]-defense[2]+bonus)*(5000 if rune==2 else 6500)//10000+1
                assert -actual[0]['delta']<=upper,'Bell did not actually block the authored physical fraction'
                count=soul(c.received[at:],c.role,state);r['samples'].append({'hit':actual[0],'reflection':reflection[0],'souls':count})
                assert count==maximum-serial,'Bell soul count did not decrease exactly once per real hit'
            assert removed(c.received[at:],c.role,state['instance']),'Exhausted Bell state remained'
        c.game.send(struct.pack('<HI',1007,0x5810));assert c.wait(1010),'Defensive skill disconnected player'
        r['errors']=[e for a in actors for e in a.errors];assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=[e for a in actors for e in a.errors])
    finally:
        if c:
            for obj in fixtures:
                if obj not in c.dead:
                    try:gm(c,f'kill {obj}')
                    except Exception:pass
        for a in reversed(actors):a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

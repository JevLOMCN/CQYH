"""Real Dragon/Scorch/FireDance and true killing-blow cooldown refresh."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump,missiles
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import point_cast,removed,attributes
from probe_rogue_sacrifice import hp
def main():
    out=Path(sys.argv[1]);mode=sys.argv[2];players=[]
    r={'success':False,'mode':mode,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(2);players.append(c);v=Tracked(1 if mode=='refresh' else 0);players.append(v)
        if mode=='refresh':players.append(Tracked(1))
        r['roles']=[a.role for a in players]
        for a in players:
            gm(a,'level 60' if a==c else 'level 59');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3')
        w=next(i for i in inventory(c.received) if i['template']==89900002)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        if mode in ('dragon','burn'):gm(c,f'equiprune 1535 {2 if mode=="dragon" else 3}')
        else:gm(c,f'equiprune 1539 {1 if mode=="refresh" else 2}')
        jump(c,29328,16688);jump(v,29328,16656)
        if len(players)==3:jump(players[2],29296,16688)
        c.drain(9)
        for a in players[1:]:a.drain(.05)
        assert not {oid for a in players for oid in a.actors if oid>>28==0}-set(r['roles']),'Foreign role'
        at=len(c.received)
        if mode=='refresh':
            # Scene142 intentionally protects low-level players. Use normal
            # eligible players and injure them through real attacks, not HP GM.
            stats=attributes(c.received)
            thresholds={a.role:max(5,min(20,int(stats[12]*3.6)-attributes(a.received)[3]-2)) for a in players[1:]}
            r['injury_thresholds']=thresholds;r['injury_attacks']=[]
            for n in range(160):
                eligible=[a for a in players[1:] if hp(a)[0]>thresholds[a.role]]
                if not eligible:break
                victim=eligible[n%len(eligible)];start=len(c.received)
                cast(c,1530,victim.role,(n+10)&255);c.drain(1.6)
                for a in players[1:]:a.drain(.02)
                actual=[h for h in hits(c.received[start:]) if h['caster']==c.role and h['target']==victim.role]
                r['injury_attacks'].append({'target':victim.role,'hp':hp(victim)[0],'hits':actual})
                assert victim.role not in c.dead,'Preparation normal attack killed fixture'
                if n%10==0:out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
            else:raise AssertionError('Could not prepare eligible victimHP with real attacks')
            jump(players[2],29584,16688);c.drain(.05)
            cast(c,1532,c.role,1);c.drain(1.6)
            point_cast(c,1537,c.position[0]+32,c.position[1],2);c.drain(1)
            jump(v,c.position[0],c.position[1]-32);c.drain(.1)
        cast(c,1538,c.role,3);c.drain(1.6)
        shot=len(c.received);cast(c,1932 if mode in ('fire','refresh') else 1931,v.role,4);c.drain(1.7)
        for a in players[1:]:a.drain(.05)
        events=c.received[shot:];r['initial_hits']=hits(events)
        expected=1932 if mode in ('fire','refresh') else 1931
        assert any(h['caster']==c.role and h['target']==v.role and h['spell']==expected and h['delta']<0 for h in r['initial_hits']),'Actual main combo damage absent'
        if mode=='burn':
            state=next(a for a in auras(events,v.role) if a['aura']==15353);r['burn']=state
            assert state['duration']==6000 and state['caster']==c.role
            c.drain(5.5);v.drain(.05)
            ticks=[struct.unpack_from('<i',p,16)[0] for k,p in c.received[shot:] if k==119 and struct.unpack_from('<HII',p,6)==(15353,c.role,v.role)]
            r['burn_ticks']=ticks;assert len(ticks)>=2 and all(x==-11 for x in ticks),'Scorch did not apply actual nativeX3ticks'
            assert removed(c.received[shot:],v.role,state['instance']),'Scorch did not expire'
        elif mode in ('dragon','fire'):
            template=15351 if mode=='dragon' else 15390
            fields=[m for m in missiles(events,c.role) if m['template']==template];r['fields']=fields
            assert fields and all(m['lifetime_frames']==48 for m in fields),'Exact three-second field assets missing'
            c.drain(1);v.drain(.05)
            child=19311 if mode=='dragon' else 19321
            r['field_hits']=[h for h in hits(c.received[shot:]) if h['caster']==c.role and h['target']==v.role and h['spell']==child and h['delta']<0]
            assert r['field_hits'],'Real delayed/field child did not damage target'
            c.drain(3.5);v.drain(.05)
            end=len(c.received);c.drain(1.5)
            assert not any(h['caster']==c.role and h['target']==v.role and h['spell']==child for h in hits(c.received[end:])),'Field damaged after natural expiry'
        else:
            assert v.role in c.dead,'Actual FireScythe killing blow missing'
            errors=len(c.errors);cast(c,1538,c.role,5);c.drain(1.6)
            assert not c.errors[errors:],'True player kill did not refresh Cold self/group cooldown'
            point_cast(c,1537,c.position[0]+32,c.position[1],6);c.drain(1)
            cast(c,1532,c.role,7);c.drain(1.6)
            assert not c.errors[errors:],'True player kill did not refresh Blink/Stealth cooldowns'
            second=players[2];jump(second,c.position[0],c.position[1]-32);c.drain(.1)
            cast(c,1932,second.role,8);c.drain(1.6);second.drain(.05)
            assert second.role in c.dead,'Second actual FireScythe kill missing'
            errors=len(c.errors);cast(c,1538,c.role,9);c.drain(.4)
            r['repeat_refresh_rejection']=c.errors[errors:]
            assert c.errors[errors:]==['Game returned error 1306'],'Kill refresh ignored native12seventcooldown'
        notices=[e for a in players for e in a.errors]
        r['success_notifications']=[e for e in notices if e=='Game returned error 9473']
        r['errors']=[e for e in notices if e!='Game returned error 9473']
        assert r['errors']==(['Game returned error 1306'] if mode=='refresh' else []),r['errors']
        r['success']=True
    except Exception as exc:
        r.update(error=str(exc),traceback=traceback.format_exc())
        if players:r['errors']=[e for a in players for e in a.errors];r['recent']=[{'id':k,'hex':p.hex()} for k,p in players[0].received[-90:] if k in (44,49,55,94,96,97,101,116,117,119,123,124)]
    finally:
        for a in reversed(players):a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

"""Natural high-defense execution, NPC-only focus accuracy, real kill healing."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory,spawn_owned_npc
from probe_archer_reactive import cast,hits
from probe_archer_mines import jump
from probe_rogue_sacrifice import hp
from probe_rogue_core import attributes
def main():
    out=Path(sys.argv[1]);mode=sys.argv[2];c=v=None;fixtures=set();r={'success':False,'mode':mode,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(5);r['role']=c.role;gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp');gm(c,'pk 3')
        w=next(i for i in inventory(c.received) if i['template']==99900100);c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        if mode=='heal':
            gm(c,'equiprune 1201 3');v=Tracked(6);r['victim_fixture']=v.role;gm(v,'level 59');gm(v,'fullhp');gm(v,'fullmp');gm(v,'pk 3')
            w=next(i for i in inventory(v.received) if i['template']==99900199);v.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert v.wait(129)
            jump(c,29328,16688);jump(v,29328,16592);c.drain(9);v.drain(.1)
            assert not {o for a in (c,v) for o in a.actors if o>>28==0}-{c.role,v.role},'Foreign role'
            for serial in range(1,5):
                cast(v,3201,c.role,serial);v.drain(1.8);c.drain(.05)
                if hp(c)[1]-hp(c)[0]>=40:break
        else:gm(c,'god') # Only protects owned outgoing-damage fixture.
        gm(c,'jump sncs1');c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5)
        assert not {o for o in c.actors if o>>28==0}-{c.role},'Foreign role'
        if mode=='execution':
            gm(c,'equiprune 1201 1');target=spawn_owned_npc(c,2191);fixtures.add(target);at=len(c.received)
            for serial in range(1,91):
                cast(c,1200,target,serial);c.drain(1.4)
                if target in c.dead:break
            r['hits']=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['spell']==1200 and h['target']==target]
            assert target in c.dead and any(-h['delta']>=1000 for h in r['hits']),'Ordinary high-defense monster never naturally executed'
        elif mode in ('focus','focus-player'):
            r['rolls']={}
            for rune in ((0,2) if mode=='focus' else ()):
                gm(c,f'equiprune 1201 {rune}');flags=[]
                for serial in range(1,21):
                    # Spider1102 applies crowd control after its fifth attack;
                    # invincibility is no CC immunity. Use actual fresh951
                    # (agility20) as in the independently accepted Rogue roll.
                    target=spawn_owned_npc(c,951);fixtures.add(target)
                    jump(c,*c.actors[target]);c.drain(.1);at=len(c.received)
                    cast(c,1200,target,serial);c.drain(1.4)
                    actual=[struct.unpack_from('<H',p,25)[0] for k,p in c.received[at:] if k==97 and struct.unpack_from('<I',p,2)[0]==c.role and struct.unpack_from('<H',p,6)[0]==1200 and struct.unpack_from('<I',p,13)[0]==target]
                    assert len(actual)==1,'Missing actual accuracy roll';flags.extend(actual)
                    if target not in c.dead:gm(c,f'kill {target}')
                    fixtures.discard(target)
                r['rolls'][str(rune)]=flags;assert len(flags)==20,'Missing actual accuracy rolls'
            if mode=='focus':assert any(f&4 for f in r['rolls']['0']) and not any(f&4 for f in r['rolls']['2']),'Focus failed monster-only hit improvement'
            gm(c,'equiprune 1201 2')
            v=Tracked(2);r['player_fixture']=v.role;gm(v,'level 60');gm(v,'fullhp');gm(v,'pk 3')
            assert attributes(v.received)[16]>100,'Player level preparation did not update actual HP cap'
            for template,slot in ((99940014,11),(99940014,12)):
                gm(v,f'additem {template} 1')
                item=next(i for i in inventory(v.received) if i['template']==template and i['container']!=0)
                v.game.send(struct.pack('<HBBBB',44,item['container'],item['slot'],0,slot));assert v.wait(129),f'Evasion gear {template} slot{slot}: {v.errors}; attributes={attributes(v.received)}'
            jump(c,29328,16688,scene=142);c.game.send(struct.pack('<HH',642,0));assert c.wait(39)
            jump(v,29328,16656,scene=142);c.drain(9);v.drain(.1)
            assert c.scene==v.scene==142 and v.role in c.actors,'Player evasion fixture must share actual scene/visibility'
            assert not {o for a in (c,v) for o in a.actors if o>>28==0}-{c.role,v.role},'Foreign role'
            r['player_agility']=attributes(v.received)[21];r['accuracy']=attributes(c.received)[20]
            assert r['player_agility']>r['accuracy'],'Player evasion fixture must actually exceed accuracy'
            at=len(c.received)
            for serial in range(1,61):
                cast(c,1200,v.role,serial);c.drain(1.4)
                if any(k==97 and struct.unpack_from('<I',p,13)[0]==v.role and struct.unpack_from('<H',p,25)[0]&4 for k,p in c.received[at:]):break
            r['player_rolls']=[struct.unpack_from('<H',p,25)[0] for k,p in c.received[at:] if k==97 and struct.unpack_from('<I',p,13)[0]==v.role]
            assert any(f&4 for f in r['player_rolls']),'No actual player dodge with Focus active'
        else:
            assert hp(c)[1]-hp(c)[0]>=25,'Health preparation did not carry into scene'
            target=spawn_owned_npc(c,5263);fixtures.add(target);before=hp(c)[0];at=len(c.received)
            cast(c,1218,target);c.drain(2)
            r['before']=before;r['after']=hp(c)[0];r['hits']=hits(c.received[at:])
            incoming=sum(-h['delta'] for h in r['hits'] if h['target']==c.role and h['delta']<0)
            assert target in c.dead,'Healing fixture was not killed by actual skill'
            assert 15<=r['after']-before+incoming<=18,'Real skill kill did not restore native15HP'
        notifications=['Game returned error 9473'];r['success_notifications']=[e for e in c.errors if e in notifications]
        r['errors']=[e for e in c.errors+(v.errors if v else []) if e not in notifications];assert not r['errors'],r['errors'];r['success']=True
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

"""Actual book-only Cold/Dart entrances and both screen-attack skillIDs."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory,spawn_owned_npc
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import point_cast,attributes,removed

def main():
    out=Path(sys.argv[1]);mode=sys.argv[2];c=v=None;fixtures=set()
    r={'success':False,'mode':mode,'owned_roles_only':True,'gui_verified':False,'book_fixture_only_no_real_unlock':True}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(2);r['role']=c.role;gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp');gm(c,'pk 3')
        w=next(i for i in inventory(c.received) if i['template']==89900002)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        if mode in ('cold','dart'):
            v=Tracked(0);r['victim']=v.role;gm(v,'level 59');gm(v,'fullhp');gm(v,'fullmp');gm(v,'pk 3')
            jump(c,29328,16688);jump(v,29328,16656);c.drain(9);v.drain(.1)
            assert not {o for a in (c,v) for o in a.actors if o>>28==0}-{c.role,v.role},'Foreign role'
            if mode=='cold':
                gm(c,'learnspell 1540 0');gm(c,'equiprune 1538 3');base=attributes(c.received)
                at=len(c.received);cast(c,1540,c.role,1);c.drain(.5)
                states=auras(c.received[at:],c.role);r['states']=states
                assert any(a['aura']==15380 and a['duration'] in (9000,12000) for a in states),'Basic Cold did not grant actual uninscribed window'
                assert not any(a['aura'] in (15381,15382,15384,15385) for a in states),'Basic Cold inherited an advanced inscription'
                assert all(attributes(c.received)[a]==base[a] for a in (18,19)),'Basic Cold inherited advanced movement speed'
                assert {15310,15350,15390}<={a['aura'] for a in states},'Learned combo readiness absent'
                for n,skill in enumerate((1930,1931,1932),2):cast(c,skill,v.role,n);c.drain(1.7);v.drain(.05)
                r['hits']=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['target']==v.role]
                assert {1930,1931,1932}<={h['spell'] for h in r['hits'] if h['delta']<0},'Basic Cold did not permit real learned combo attacks'
                cold=next(a for a in states if a['aura']==15380);assert removed(c.received[at:],c.role,cold['instance']),'Final combo did not consume Basic Cold'
            else:
                gm(c,'learnspell 1549 0');base=attributes(v.received);at=len(c.received)
                cast(c,1549,v.role,1);c.drain(2);v.drain(.05)
                r['hits']=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['target']==v.role and h['spell']==1549]
                assert r['hits'] and r['hits'][0]['delta']<0,'Basic Dart did not actually hit'
                assert any(a['aura']==15410 and a['duration']==4000 for a in auras(c.received[at:],v.role)),'Basic Dart delay marker missing'
                c.drain(3);v.drain(.05);r['slowed_attributes']=attributes(v.received)
                slow=next(a for a in auras(c.received[at:],v.role) if a['aura']==15411)
                assert attributes(v.received)[18]==base[18] and attributes(v.received)[19]==base[19]+base[19]//2,'Basic Dart did not apply native50percent run-only slow'
                assert not any(a['aura']==15412 for a in auras(c.received[at:],c.role)),'Basic Dart incorrectly granted Pursuit'
                c.drain(7);v.drain(.05);assert removed(c.received[at:],v.role,slow['instance'])
                assert all(attributes(v.received)[a]==base[a] for a in (18,19)),'Basic Dart slow did not roll back'
        else:
            skill=1543 if mode=='flowers' else 1544;gm(c,f'learnspell {skill} 0')
            if mode=='night-rune':gm(c,'equiprune 1544 1')
            gm(c,'god');at=len(c.received);gm(c,'jump sncs1');assert any(k==41 for k,p in c.received[at:]) or c.wait(41)
            c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5)
            assert not {o for o in c.actors if o>>28==0}-{c.role},'Foreign role'
            for _ in range(2):fixtures.add(spawn_owned_npc(c,5263))
            at=len(c.received);point_cast(c,skill,*c.position,1);c.drain(3.2)
            r['hits']=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['spell']==skill and h['target'] in fixtures and h['delta']<0]
            assert {h['target'] for h in r['hits']}==fixtures,'Screen attack failed to actually damage both owned NPCs'
            assert all(sum(h['target']==target for h in r['hits'])==1 for target in fixtures),'Screen attack duplicated its damage'
            if skill==1544:
                states=auras(c.received[at:],c.role);r['states']=states
                assert {15440,15441}<={a['aura'] for a in states},'Actual NightFX states absent'
            r['post_cast_ping']=True;c.game.send(struct.pack('<HI',1007,0x5731));assert c.wait(1010),'Screen attack disconnected player'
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

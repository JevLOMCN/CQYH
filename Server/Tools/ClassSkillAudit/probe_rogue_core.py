"""Owned WS checks for authoritative Blink, Stealth and Precision."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory,spawn_owned_npc
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits

def attributes(events):return {p[2]:struct.unpack_from('<i',p,3)[0] for k,p in events if k==77}
def removed(events,role,instance):return any(k==117 and struct.unpack_from('<II',p,2)==(role,instance) for k,p in events)
def point_cast(c,skill,x,y,serial=1):c.game.send(struct.pack('<HHBBIHHH',34,skill,serial,1,0,x,y,0))

def main():
    out=Path(sys.argv[1]);mode=sys.argv[2];rune=int(sys.argv[3]) if len(sys.argv)>3 else 0
    c=None;fixtures=set();r={'success':False,'mode':mode,'rune':rune,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex
    secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(2);r['role']=c.role
        gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp')
        dagger=next(i for i in inventory(c.received) if i['template']==89900002)
        c.game.send(struct.pack('<HBBBB',44,dagger['container'],dagger['slot'],0,0));assert c.wait(129)
        if mode=='precision':
            baseline=attributes(c.received);r['baseline']=baseline
            assert baseline[20]>=15,'Learned Precision is not automatically active'
            if rune:gm(c,f'equiprune 1534 {rune}')
            current=attributes(c.received);r['attributes']=current
            if rune==2:assert current[12]<baseline[12] and current[13]>baseline[13],'Chaos stabbing lower/upper changes missing'
            transition=len(c.received);gm(c,'jump sncs1');assert any(k==41 for k,p in c.received[transition:]) or c.wait(41)
            c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5)
            at=len(c.received)
            for serial in range(1,7):
                target=spawn_owned_npc(c,5218);fixtures.add(target);cast(c,1530,target,serial);c.drain(1)
                if target not in c.dead:gm(c,f'kill {target}')
                fixtures.discard(target)
                if any(h['caster']==c.role and h['spell']==1530 and h['delta']<0 for h in hits(c.received[at:])):break
            r['hits']=hits(c.received[at:]);assert any(h['spell']==1530 and h['delta']<0 for h in r['hits']),'Normal attack never dealt real damage'
        else:
            skill=1537 if mode=='blink' else 1532
            if rune:gm(c,f'equiprune {skill} {rune}')
            jump(c,29328,16688);c.drain(9)
            assert not [o for o in c.actors if o>>28==0 and o!=c.role],'Foreign role'
            baseline=attributes(c.received);at=len(c.received)
            if mode=='blink':
                error=len(c.errors);point_cast(c,1537,c.position[0]+256,c.position[1]);c.drain(.3)
                r['out_of_range']=c.errors[error:];assert r['out_of_range']==['Game returned error 1303'],r['out_of_range']
                start=c.position;scene=c.scene;at=len(c.received)
                candidates=[(start[0],start[1]-32*n) for n in (4,3,2,1)]
                target=next(pos for pos in candidates if pos not in c.actors.values())
                point_cast(c,1537,*target,2);c.drain(2.2)
                r['blink']={'start':start,'target':target,'end':c.position,'scene_before':scene,'scene_after':c.scene,
                    'corrections':[p.hex() for k,p in c.received[at:] if k==44 and struct.unpack_from('<I',p,2)[0]==c.role]}
                assert c.position==target and r['blink']['corrections'],'No actual coordinate relocation'
                assert scene==c.scene and not any(k in (33,39,41) for k,p in c.received[at:]),'Blink removed/re-entered the casting role'
                if rune==3:
                    assert any(a['aura']==15370 and a['duration']==5000 for a in auras(c.received[at:],c.role))
                    c.drain(3.5)
                    r['speed_changes']={}
                    for attr in (18,19):
                        values=[struct.unpack_from('<i',p,3)[0] for k,p in c.received[at:] if k==77 and p[2]==attr]
                        r['speed_changes'][attr]=values
                        assert values and min(values)<baseline[attr] and values[-1]==baseline[attr],('Blink speed did not apply/rollback',attr,values)
                error=len(c.errors);point_cast(c,1537,c.position[0],c.position[1]+32,3);c.drain(.3)
                r['cooldown_rejection']=c.errors[error:];assert r['cooldown_rejection']==['Game returned error 1306']
            else:
                cast(c,1532,c.role);c.drain(.25)
                state=next(a for a in auras(c.received[at:],c.role) if a['aura']==(15320,15321,15323,15325)[rune]);r['stealth']=state
                assert state['duration']==(15000 if rune==3 else 11000)
                if mode=='expiry':
                    c.drain(state['duration']/1000+.2);assert removed(c.received[at:],c.role,state['instance']),'Stealth did not naturally expire'
                else:
                    start=c.position;r['walk_attempts']=[]
                    for dx,dy in ((0,-32),(32,0),(0,32),(-32,0)):
                        dest=(start[0]+dx,start[1]+dy)
                        if dest in [pos for oid,pos in c.actors.items() if oid not in c.dead and oid!=c.role]:continue
                        c.game.send(struct.pack('<HHH',18,*dest));c.drain(.8)
                        r['walk_attempts'].append({'target':dest,'end':c.position})
                        if c.position!=start:break
                    assert c.position!=start,'All walking fixture neighbors were blocked'
                    assert not removed(c.received[at:],c.role,state['instance']),'Walking incorrectly cancelled Stealth'
                    cast(c,1538,c.role,2);c.drain(.5)
                    assert not removed(c.received[at:],c.role,state['instance']),'Coldblood incorrectly cancelled Stealth'
                    c.game.send(struct.pack('<HHH',17,c.position[1]-64,c.position[0]));c.drain(1)
                    assert removed(c.received[at:],c.role,state['instance']),'Running did not break Stealth'
                    if rune==1:
                        values=[struct.unpack_from('<i',p,3)[0] for k,p in c.received[at:] if k==77 and p[2]==18]
                        r['walk_changes']=values;assert min(values)<baseline[18] and values[-1]==baseline[18]
                    if rune==2:
                        burst=next(a for a in auras(c.received[at:],c.role) if a['aura']==15324);r['break_burst']=burst
                        target=spawn_owned_npc(c,5218);fixtures.add(target);shot=len(c.received)
                        cast(c,1530,target,3);c.drain(1)
                        assert any(a['aura']==15326 for a in auras(c.received[shot:],c.role)),'Afterimage presentation missing'
                        assert removed(c.received[shot:],c.role,burst['instance']),'Stealth-breaking hit was not consumed'
        c.game.send(struct.pack('<HI',1007,0x174267));assert c.wait(1010),'Skill flow disconnected'
        r['errors']=c.errors
        if mode!='blink':assert not c.errors,c.errors
        r['success']=True
    except Exception as exc:
        r.update(error=str(exc),traceback=traceback.format_exc())
        if c:r['errors']=c.errors;r['recent']=[{'id':k,'hex':p.hex()} for k,p in c.received[-100:] if k in (44,46,48,49,77,94,96,97,116,117)]
    finally:
        if c:
            for obj in fixtures:
                if obj not in c.dead:
                    try:gm(c,f'kill {obj}')
                    except Exception:pass
            c.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

"""Owned PvP declaration progression, real finisher and subsequent consumption."""
from pathlib import Path
import json,secrets,struct,sys,time,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import removed,attributes
OWNERS=(15480,15400,15442,15430);TARGETS=(15487,15438,15448,15436);COUNTERS=(15486,15404,15447,15435)

def main():
    out=Path(sys.argv[1]);rune=int(sys.argv[2]);c=v=None;r={'success':False,'rune':rune,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(2);v=Tracked(0);r.update(rogue=c.role,victim=v.role)
        for who,level in ((c,60),(v,59)):
            gm(who,f'level {level}');gm(who,'fullhp');gm(who,'fullmp');gm(who,'pk 3')
        weapon=next(i for i in inventory(c.received) if i['template']==89900002)
        c.game.send(struct.pack('<HBBBB',44,weapon['container'],weapon['slot'],0,0));assert c.wait(129)
        gm(c,f'equiprune 1548 {rune}');jump(c,29328,16688);jump(v,29328,16656);c.drain(9);v.drain(.1)
        assert not {o for who in (c,v) for o in who.actors if o>>28==0}-{c.role,v.role},'Foreign role'
        baseline=attributes(c.received);r['baseline_attributes']=baseline
        at=len(c.received);declared=time.monotonic();cast(c,1548,v.role);c.drain(2.2);v.drain(.05)
        if rune:
            current=attributes(c.received);r['active_attributes']=current
            for attr in ((12,13) if rune==1 else (20,) if rune==2 else (21,)):
                assert current[attr]==baseline[attr]+4,('Inscription stat bonus absent',attr,current,baseline)
            assert all(current[a]==baseline[a]-1 for a in (18,19)),'Declaration base speed did not apply'
        owner=next(a for a in auras(c.received[at:],c.role) if a['aura']==OWNERS[rune]);target=next(a for a in auras(c.received[at:],v.role) if a['aura']==TARGETS[rune])
        assert target['caster']==c.role;r.update(owner_state=owner,target_state=target)
        r['attacks']=[];limit=4 if rune==1 else 5
        for i in range(limit+2):
            shot=len(c.received);cast(c,1530,v.role,10+i);c.drain(1.55);v.drain(.05)
            r['attacks'].append([h for h in hits(c.received[shot:]) if h['caster']==c.role and h['target']==v.role and h['spell']==1530])
            if removed(c.received[at:],c.role,owner['instance']):break
        actual=[h for batch in r['attacks'] for h in batch if h['delta']<0];r['actual_hits']=actual
        assert len(actual)==limit,('Declaration did not consume on exact successful-hit count',actual)
        assert -actual[-1]['delta']>max(-h['delta'] for h in actual[:-1])+20,'Final hit has no larger burst'
        assert removed(c.received[at:],c.role,owner['instance']) and removed(c.received[at:],v.role,target['instance']),'Declaration markers survived final hit'
        states=auras(c.received[at:],c.role);assert any(a['aura']==COUNTERS[rune] for a in states),'No native progression counter'
        shot=len(c.received);cast(c,1530,v.role,30);c.drain(1.6)
        r['after_consumption']=[h for h in hits(c.received[shot:]) if h['caster']==c.role and h['target']==v.role and h['delta']<0]
        assert all(-h['delta']<-actual[-1]['delta']/2 for h in r['after_consumption']),'Finisher kept repeating after consumption'
        if rune==3:
            assert any(a['aura']==49162 and a['duration']==1000 for a in states),'Chase hit speed missing'
            assert any(a['aura']==49163 and a['duration']==3000 for a in states),'Chase finisher speed missing'
            changes={a:[struct.unpack_from('<i',p,3)[0] for k,p in c.received[at:] if k==77 and p[2]==a] for a in (18,19)}
            r['speed_changes']=changes
            assert all(min(changes[a])<=baseline[a]-2 for a in (18,19)),'Chase did not change actual movement attributes'
        if rune:
            c.drain(4.2);r['restored_attributes']=attributes(c.received)
            for attr in ((12,13,18,19) if rune==1 else (20,18,19) if rune==2 else (21,18,19)):
                assert attributes(c.received)[attr]==baseline[attr],('Declaration stat/speed did not roll back',attr)
        if rune==2:
            c.drain(max(0,16.5-(time.monotonic()-declared)));shot=len(c.received)
            cast(c,1548,v.role,31);c.drain(.7)
            assert any(a['aura']==OWNERS[rune] for a in auras(c.received[shot:],c.role)),'Native20sCDminus5sfinisher reduction did not permit real recast at16.5s'
        r['errors']=c.errors+v.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc())
    finally:
        for who in (v,c):
            if who:who.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

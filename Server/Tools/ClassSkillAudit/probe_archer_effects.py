"""Real HP/MP ticks and movement-attribute rollback on owned characters."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
def main():
    out=Path(sys.argv[1]);skill=int(sys.argv[2]);rune=int(sys.argv[3]);c=v=None
    r={'success':False,'skill':skill,'rune':rune,'gui_verified':False,'owned_roles_only':True}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(3);v=Tracked(0);r.update(archer=c.role,victim=v.role)
        for who,level in ((c,60),(v,59)):
            gm(who,f'level {level}');gm(who,'fullhp');gm(who,'fullmp');gm(who,'pk 3')
        weapon=next(i for i in inventory(c.received) if i['template']==99900070)
        c.game.send(struct.pack('<HBBBB',44,weapon['container'],weapon['slot'],0,0));assert c.wait(129)
        gm(c,f'equiprune {skill} {rune}');jump(c,29296,16688);jump(v,c.position[0]+64,c.position[1]+64)
        c.drain(9);v.drain(.2)
        # Native overlap resolution may relocate a GM fixture once per8s.
        # Follow authoritative44 coordinates before arranging the diagonal line.
        for _ in range(3):
            if v.position[0]-c.position[0]==v.position[1]-c.position[1] and v.position[0]!=c.position[0]:break
            jump(v,c.position[0]+64,c.position[1]+64);c.drain(9);v.drain(.2)
        assert v.position[0]-c.position[0]==v.position[1]-c.position[1],('Fixture no longer on diagonal',c.position,v.position)
        assert not [o for o in c.actors if o>>28==0 and o not in (c.role,v.role)],'Foreign role'
        r['positions']={'caster':c.position,'target':v.position,'sent_target':c.actors.get(v.role,c.position),'observed_caster':v.actors.get(c.role),'self_actor':c.actors.get(c.role)}
        baseline={p[2]:struct.unpack_from('<i',p,3)[0] for k,p in v.received if k==77 and p[2] in (18,19)}
        at=len(c.received);vt=len(v.received);cast(c,skill,v.role);c.drain(11);v.drain(.2)
        r['final_position']=c.position
        r['combat_packets']=[{'id':k,'hex':p.hex()} for k,p in c.received[at:] if k in (46,47,48,49,93,94,95,96)]
        r['states']=auras(c.received[at:],v.role);r['hits']=hits(c.received[at:]);r['baseline_speed']=baseline
        r['ticks']=[{'aura':struct.unpack_from('<H',p,6)[0],'caster':struct.unpack_from('<I',p,8)[0],'target':struct.unpack_from('<I',p,12)[0],'delta':struct.unpack_from('<i',p,16)[0]} for k,p in c.received[at:] if k==119]
        r['mana']=[struct.unpack_from('<i',p,2)[0] for k,p in v.received[vt:] if k==79]
        r['speed_changes']=[{'attribute':p[2],'value':struct.unpack_from('<i',p,3)[0]} for k,p in v.received[vt:] if k==77 and p[2] in (18,19)]
        expected=20481 if skill==2048 else 20500 if rune==1 else 20501
        assert any(s['aura']==expected for s in r['states']),'Advertised state missing'
        assert any(h['caster']==c.role and h['target']==v.role and h['delta']<0 for h in r['hits']),'Primary missed'
        if expected==20501:
            for attr in (18,19):
                values=[x['value'] for x in r['speed_changes'] if x['attribute']==attr]
                assert values and max(values)>baseline[attr] and values[-1]==baseline[attr],('Slow did not apply/rollback',attr,values,baseline)
        else:
            ticks=[x for x in r['ticks'] if x['aura']==expected and x['target']==v.role and x['caster']==c.role and x['delta']<0]
            assert len(ticks)>=3,('No repeating native HP damage',ticks)
            if skill==2048:assert sum(b<a for a,b in zip(r['mana'],r['mana'][1:]))>=2,'No periodic MP drain'
        r['errors']=c.errors+v.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc())
    finally:
        for who in (v,c):
            if who:who.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

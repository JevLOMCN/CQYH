"""Physical guard, magic exclusion, actual Wind attributes and rollback."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_states import Timed
from probe_archer_mines import jump
from probe_archer_reactive import cast,hits,auras
def main():
    out=Path(sys.argv[1]);job=int(sys.argv[2]);c=v=None;r={'success':False,'attacker_class':job,'gui_verified':False,'owned_roles_only':True}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Timed();v=Tracked(job);r.update(archer=c.role,attacker=v.role)
        weapons={2:89900002,3:99900070,6:99900199}
        for who,level,weaponid in ((c,60,99900070),(v,59,weapons[job])):
            gm(who,f'level {level}');gm(who,'fullhp');gm(who,'fullmp');gm(who,'pk 3')
            weapon=next(i for i in inventory(who.received) if i['template']==weaponid)
            who.game.send(struct.pack('<HBBBB',44,weapon['container'],weapon['slot'],0,0));assert who.wait(129)
        gm(c,'equiprune 2049 1');jump(c,29296,16688);jump(v,c.position[0]+32,c.position[1]+32);c.drain(5.5);v.drain(.1)
        assert not [o for o in c.actors if o>>28==0 and o not in (c.role,v.role)],'Foreign role'
        baseline={p[2]:struct.unpack_from('<i',p,3)[0] for k,p in c.received if k==77 and p[2] in (14,15,18,19)}
        if job==3:cast(v,2057,v.role);v.drain(.4);c.drain(.1)
        at=len(c.received);cast(c,2049,c.role);c.drain(.3)
        skill={2:1530,3:2041,6:3201}[job];cast(v,skill,c.role);v.drain(1.1);c.drain(.2)
        r['states']=auras(c.received[at:],c.role);r['hits']=hits(c.received[at:]);incoming=[h for h in r['hits'] if h['caster']==v.role and h['target']==c.role]
        assert incoming,'No real incoming attack'
        if job==6:assert any(h['delta']<0 for h in incoming),'Divine Grace incorrectly blocked magic'
        else:
            assert all(h['delta']==0 for h in incoming),'Physical attack bypassed Divine Grace'
            if job==3:assert {2041,20571,20572}<={h['spell'] for h in incoming},'Physical/Archery branches not all exercised'
        assert {20492,20493}<={s['aura'] for s in r['states']},'Both protection states not present'
        if job==3:
            c.drain(12);r['baseline']=baseline;r['attribute_changes']={}
            for attr in (14,15,18,19):
                values=[struct.unpack_from('<i',p,3)[0] for k,p in c.received[at:] if k==77 and p[2]==attr];r['attribute_changes'][attr]=values
                assert values and values[-1]==baseline[attr],('Wind attribute did not rollback',attr,values,baseline)
                assert max(values)>baseline[attr] if attr in (14,15) else min(values)<baseline[attr]
        r['errors']=c.errors+v.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc())
    finally:
        for who in (v,c):
            if who:who.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

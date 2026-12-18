"""Natural Star Rift burst hurts an armored NPC without ordinary poison DOT."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory,spawn_owned_npc
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import attributes
def main():
    out=Path(sys.argv[1]);c=None;target=None;r={'success':False,'owned_roles_only':True,'gui_verified':False,'incoming_invincibility_fixture_only':True}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(2);r['role']=c.role;gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp');gm(c,'god')
        w=next(i for i in inventory(c.received) if i['template']==89900002)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        gm(c,'equiprune 1533 5');at=len(c.received);gm(c,'jump sncs1');assert any(k==41 for k,p in c.received[at:]) or c.wait(41)
        c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5)
        assert not {o for o in c.actors if o>>28==0}-{c.role},'Foreign role'
        target=spawn_owned_npc(c,2191);jump(c,*c.actors[target]);c.drain(.2)
        at=len(c.received);cast(c,1533,c.role,1);c.drain(.6)
        r['coating']=next(a for a in auras(c.received[at:],c.role) if a['aura']==15300)
        r['attempts']=[];found=False
        for n in range(40):
            if max(abs(a-b) for a,b in zip(c.position,c.actors[target]))>32:jump(c,*c.actors[target]);c.drain(.1)
            shot=len(c.received);cast(c,1530,target,n+2);c.drain(1.6)
            actual=[h for h in hits(c.received[shot:]) if h['caster']==c.role and h['target']==target]
            states=auras(c.received[shot:],target);r['attempts'].append({'hits':actual,'states':states})
            burst=[h for h in actual if h['spell']==15336 and h['delta']<0]
            if burst:r['burst']=burst;found=True;break
        assert found,'No actual naturally triggered Star Rift burst'
        stats=attributes(c.received);expected=(stats[12]*3500//10000,stats[13]*3500//10000);r['expected_burst_bounds']=expected
        assert expected[0]>0 and all(expected[0]<=-h['delta']<=expected[1] for h in r['burst']),'Native0.35coefficient did not bypass actual20defense'
        c.drain(5.5)
        assert not any(a['aura']==15304 for a in auras(c.received[at:],target)),'Star Rift retained ordinary poisonDOT'
        assert not any(k==119 and struct.unpack_from('<H',p,6)[0]==15304 and struct.unpack_from('<I',p,12)[0]==target for k,p in c.received[at:]),'Star Rift still dealt ordinary poisonDOT'
        r['errors']=c.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=c.errors if c else [])
    finally:
        if c:
            if target and target not in c.dead:
                try:gm(c,f'kill {target}')
                except Exception:pass
            c.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

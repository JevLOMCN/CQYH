"""Heart Envy: actual poisoned enemy summon receives the nativeX3 bonus."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import point_cast,attributes
def main():
    out=Path(sys.argv[1]);c=v=None;r={'success':False,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(2);v=Tracked(2);r['roles']=[c.role,v.role]
        for a in (c,v):
            gm(a,'level 60' if a==c else 'level 59');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3')
            w=next(i for i in inventory(a.received) if i['template']==89900002)
            a.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert a.wait(129)
        gm(c,'equiprune 1533 2');gm(v,'equiprune 1546 1')
        jump(c,29328,16688);jump(v,29392,16688);c.drain(9);v.drain(.1)
        assert not {o for a in (c,v) for o in a.actors if o>>28==0}-{c.role,v.role},'Foreign role'
        before=set(v.npcs);point_cast(v,1546,29328,16656);v.drain(1.6);c.drain(.1)
        guard=next(o for o,n in v.npcs.items() if o not in before and n.get('template')==2492)
        r['guard']=guard;r['stats']=attributes(c.received);r['baseline']=[]
        for n in range(2):
            at=len(c.received);cast(c,1530,guard,n+1);c.drain(1.6);v.drain(.05)
            r['baseline'] += [h for h in hits(c.received[at:]) if h['caster']==c.role and h['target']==guard and h['spell']==1530]
        assert r['baseline'],'No real unpoisoned summon damage'
        cast(c,1533,c.role,3);c.drain(.6)
        r['attempts']=[];found=False
        for n in range(8):
            at=len(c.received);cast(c,1530,guard,n+4);c.drain(1.6);v.drain(.05)
            actual=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['target']==guard and h['spell']==1530]
            states=auras(c.received[at:],guard);r['attempts'].append({'hits':actual,'states':states})
            if any(a['aura']==15331 and a['caster']==c.role for a in states):
                assert actual and actual[0]['delta']<0,'Natural poison proc lacked real hit'
                r['poisoned_hit']=actual[0]
                assert -actual[0]['delta']>=min(-h['delta'] for h in r['baseline'])+9,'NativeX3summon bonus absent'
                found=True;break
        assert found,'No natural poison proc before the actual20s guard lifetime'
        r['errors']=c.errors+v.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=(c.errors if c else [])+(v.errors if v else []))
    finally:
        for a in (v,c):
            if a:a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

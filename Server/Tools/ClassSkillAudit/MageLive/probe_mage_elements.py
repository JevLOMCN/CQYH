"""Live ordinary2558 four-cast cycle; only after explicit online handoff."""
from pathlib import Path
import json,secrets,struct,sys,traceback
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
sys.path.insert(0,str(HERE.parent/"Taoist"))
from live_helpers import Checked as Tracked,learn_owned
from probe_skills import gm,inventory,spawn_owned_npc
from probe_archer_reactive import cast,auras,hits

def main():
    assert "--window-confirmed" in sys.argv,"Requires assigned WS window"
    out=Path(sys.argv[1]);c=None;fixtures=set()
    r=dict(success=False,owned_roles_only=True,gui_verified=False,scope='2558base rune0 fire cycle; no rune/field/GUI claim')
    original=secrets.token_hex
    secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        from fixtures import runtime_stamp
        r.update(runtime_stamp())
        c=Tracked(1);assert c.role!=192;r['role']=c.role
        gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp')
        gm(c,'additem 99900003 1')
        weapon=next(i for i in inventory(c.received) if i['template']==99900003)
        c.game.send(struct.pack('<HBBBB',44,weapon['container'],weapon['slot'],0,0));assert c.wait(129)
        gm(c,'jump sncs1');c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5)
        assert not {o for o in c.actors if o>>28==0}-{c.role},'Foreign role'
        learn_owned(c,2558,0);learn_owned(c,2531,0)
        r['casts']=[]
        for i in range(4):
            # Fresh equivalent NPC avoids dead-target fake successes and keeps
            # all four casts normal. GM only prepares mana and fixtures.
            target=spawn_owned_npc(c,951);fixtures.add(target);gm(c,'fullmp')
            at=len(c.received);errors=len(c.errors);cast(c,2531,target,i+1);c.drain(2.2)
            entry=dict(index=i+1,auras=auras(c.received[at:],c.role),
                       hits=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['target']==target],
                       errors=c.errors[errors:])
            r['casts'].append(entry)
            assert not entry['errors'] and any(h['delta']<0 for h in entry['hits']),'No real fireball hit'
            if i<3:assert any(a['aura']==25583+i for a in entry['auras']),'Natural elemental layer missing'
            else:
                assert not any(a['aura']==25580 for a in entry['auras']),'Fourth cast re-credited instead of consuming'
        # Counts/visuals and true hits alone do not quantify probabilistic
        # damage. Leave this explicit, do not label the coefficient verified.
        r['damage_coefficient_quantified']=False
        c.game.send(struct.pack('<HI',1007,0x5804));assert c.wait(1010)
        r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=c.errors if c else [])
    finally:
        if c:
            for obj in fixtures:
                if obj not in c.dead:
                    try:gm(c,f'kill {obj}')
                    except Exception:pass
            c.close()
        secrets.token_hex=original
        out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1

if __name__=='__main__':sys.exit(main())

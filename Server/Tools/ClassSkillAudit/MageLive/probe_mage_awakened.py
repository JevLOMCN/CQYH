"""Run ONLY after explicit window handoff; normal WS damage/phase/CD evidence."""
from pathlib import Path
import json, secrets, struct, sys, traceback
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
sys.path.insert(0,str(HERE.parent/"Taoist"))
from live_helpers import Checked as Tracked,learn_owned
from probe_skills import gm,inventory,spawn_owned_npc
from probe_rogue_core import point_cast

def impacts(events, role, skill, fixtures):
    return [dict(target=struct.unpack_from('<I',p,13)[0],
                 delta=struct.unpack_from('<i',p,17)[0], phase=p[27], packet=p.hex())
            for k,p in events if k==97 and len(p)==28
            and struct.unpack_from('<I',p,2)[0]==role
            and struct.unpack_from('<H',p,6)[0]==skill
            and struct.unpack_from('<I',p,13)[0] in fixtures]

def main():
    assert "--window-confirmed" in sys.argv,"Requires assigned WS window"
    out=Path(sys.argv[1]);skill=int(sys.argv[2]);assert skill in (2552,2553,2551)
    r=dict(success=False,skill=skill,owned_roles_only=True,gui_verified=False)
    c=None;fixtures=set()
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
        gm(c,'jump sncs1')
        c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5)
        assert not {o for o in c.actors if o>>28==0}-{c.role},'Foreign role'
        learn_owned(c,skill,0)
        for _ in range(2):fixtures.add(spawn_owned_npc(c,951))
        at=len(c.received);errors=len(c.errors)
        point_cast(c,skill,*c.position);c.drain(3)
        r['impacts']=impacts(c.received[at:],c.role,skill,fixtures)
        expected=[0,1,2] if skill==2553 else [0]
        for target in fixtures:
            records=[h for h in r['impacts'] if h['target']==target]
            assert sorted(h['phase'] for h in records)==expected,('Wrong actual damage phases',target,records)
            assert all(h['delta']<0 for h in records),('No real HP loss',records)
        assert not c.errors[errors:],c.errors[errors:]
        r['cast_errors']=c.errors[errors:]
        c.drain(2)  # Leave native preparation/hard time before testing the CD.
        at=len(c.received);errors=len(c.errors)
        point_cast(c,skill,*c.position,serial=2);c.drain(3)
        r['cooldown_errors']=c.errors[errors:]
        r['cooldown_impacts']=impacts(c.received[at:],c.role,skill,fixtures)
        if skill in (2552,2553):
            assert r['cooldown_errors']==['Game returned error 1306'] and not r['cooldown_impacts'],'Normal cooldown failed'
        c.game.send(struct.pack('<HI',1007,0x5802));assert c.wait(1010),'Connection lost'
        r['success']=True
    except Exception as exc:
        r.update(error=str(exc),traceback=traceback.format_exc(),errors=c.errors if c else [])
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

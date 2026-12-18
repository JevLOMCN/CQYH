"""Normal2559 request -> actual field -> damage -> expiry and cooldown evidence."""
from pathlib import Path
import json,secrets,struct,sys,traceback
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
sys.path.insert(0,str(HERE.parent/"Taoist"))
from live_helpers import Checked as Tracked,learn_owned,equip_owned_weapon_rune
from probe_skills import gm,inventory,spawn_owned_npc
from probe_rogue_core import point_cast
from probe_archer_reactive import hits

def main():
    assert "--window-confirmed" in sys.argv,"Requires assigned WS window"
    out=Path(sys.argv[1]);rune=int(sys.argv[2]);assert 0<=rune<=3
    c=None;fixtures=set();r=dict(success=False,rune=rune,owned_roles_only=True,gui_verified=False,
                                probability_quantified=False,player_resistance_verified=False)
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
        learn_owned(c,2559,0)
        if rune:r['physical_rune']=equip_owned_weapon_rune(c,2559,rune)
        for _ in range(2):fixtures.add(spawn_owned_npc(c,951))
        pos=c.actors[next(iter(fixtures))];at=len(c.received);errors=len(c.errors)
        point_cast(c,2559,*pos);c.drain(2)
        r['fields']=[dict(object=struct.unpack_from('<I',p,4)[0],template=struct.unpack_from('<H',p,12)[0],packet=p.hex())
                     for k,p in c.received[at:] if k==123 and len(p)==30 and struct.unpack_from('<I',p,8)[0]==c.role]
        assert len(r['fields'])==1,'Expected one actual starfall field'
        expected=25592+rune if rune else None
        assert (r['fields'][0]['template']==expected) if rune else (25590<=r['fields'][0]['template']<=25592)
        r['hits']=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['target'] in fixtures and 25590<=h['spell']<=25592]
        assert {h['target'] for h in r['hits'] if h['delta']<0}==fixtures,'Real field damage missing'
        assert all(sum(h['target']==target for h in r['hits'])==1 for target in fixtures),'Duplicate field pulse'
        assert not c.errors[errors:],c.errors[errors:]
        at=len(c.received);c.drain(1)
        assert not [h for h in hits(c.received[at:]) if 25590<=h['spell']<=25592],'Field kept damaging after lifetime'
        errors=len(c.errors);at=len(c.received);point_cast(c,2559,*pos,serial=2);c.drain(1)
        r['cooldown_errors']=c.errors[errors:]
        assert r['cooldown_errors'] and not [h for h in hits(c.received[at:]) if 25590<=h['spell']<=25592],'Normal cooldown failed'
        c.game.send(struct.pack('<HI',1007,0x5805));assert c.wait(1010),'Connection lost'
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

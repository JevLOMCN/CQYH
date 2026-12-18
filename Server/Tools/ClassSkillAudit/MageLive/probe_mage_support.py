"""Normal WS2554/2557 assertions; run only after explicit online handoff."""
from pathlib import Path
import json,secrets,struct,sys,time,traceback
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
sys.path.insert(0,str(HERE.parent/"Taoist"))
from live_helpers import Checked as Tracked,learn_owned,equip_owned_weapon_rune
from probe_skills import gm,inventory
from probe_rogue_core import point_cast,attributes
from probe_archer_reactive import cast,auras
from fixtures import blink_landing

def mp(events):
    values=[struct.unpack_from('<i',p,2)[0] for k,p in events if k==79 and len(p)==6]
    assert values,'No real current-MP79 update'
    return values[-1]

def main():
    assert "--window-confirmed" in sys.argv,"Requires assigned WS window"
    out=Path(sys.argv[1]);mode=sys.argv[2];assert mode in ('blink','arcana')
    rune=int(sys.argv[3]) if len(sys.argv)>3 else 0
    c=None;r=dict(success=False,mode=mode,rune=rune,owned_roles_only=True,gui_verified=False)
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
        skill=2554 if mode=='blink' else 2557
        gm(c,'jump sncs1');c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5)
        assert not {o for o in c.actors if o>>28==0}-{c.role},'Foreign role'
        learn_owned(c,skill,0)
        if mode=='blink' and rune==2:learn_owned(c,2535,0)
        if rune:r['physical_rune']=equip_owned_weapon_rune(c,skill,rune)
        gm(c,'fullmp');c.drain(.2)
        before_mp=mp(c.received);before_attrs=attributes(c.received);before_pos=c.position
        at=len(c.received);errors=len(c.errors)
        if mode=='blink':
            destination,terrain=blink_landing(c);r['landing_fixture']=terrain;r['requested_position']=destination
            point_cast(c,skill,*destination)
        else:cast(c,skill,c.role)
        c.drain(1)
        assert not c.errors[errors:],c.errors[errors:]
        r.update(before_mp=before_mp,after_mp=mp(c.received),before_position=before_pos,after_position=c.position,
                 new_auras=auras(c.received[at:],c.role))
        assert before_mp-r['after_mp']==(300 if mode=='blink' else 4),'Wrong real MP charge'
        if mode=='blink':
            assert c.position!=before_pos,'No authoritative relocation'
            assert max(abs(c.position[i]-before_pos[i]) for i in range(2))<=160,'Blink exceeded5grids'
            assert any(a['aura']==25540 for a in r['new_auras']),'No natural overload'
            if rune==1:
                assert any(a['aura']==25541 for a in r['new_auras']),'Blink maxMP aura missing'
                assert attributes(c.received).get(17,before_attrs[17])>before_attrs[17],'No real maxMP increase'
                c.drain(5.2)
                assert attributes(c.received).get(17,before_attrs[17])==before_attrs[17],'Blink maxMP failed natural rollback'
            if rune==2:assert any(25350<=a['aura']<=25356 for a in r['new_auras']),'Learned shield was not applied'
            c.drain(5.5)
            # Refill only resources on this owned fixture so natural recovery
            # between MP snapshots cannot disguise the second authored charge.
            gm(c,'fullmp');c.drain(.2)
            r['repeat_book']=dict(c.book[skill])
            current=c.position;available=mp(c.received);at=len(c.received);errors=len(c.errors)
            point_cast(c,skill,before_pos[0],before_pos[1],serial=2);c.drain(1)
            r['repeat']=dict(available_mp=available,after_mp=mp(c.received),before=current,after=c.position,errors=c.errors[errors:])
            if available<600:
                assert c.errors[errors:] and c.position==current and mp(c.received)==available,'Overload low-MP rejection failed'
            else:
                assert not c.errors[errors:] and c.position!=current and available-mp(c.received)==600,'Second real cost was not doubled'
        else:
            after=attributes(c.received);r['after_attributes']=after
            assert after.get(9,before_attrs[9])>before_attrs[9],'No actual max-magic bonus'
            assert after.get(16,before_attrs[16])>before_attrs[16],'No actual max-HP bonus'
            expected=25571+rune;state=next(a for a in r['new_auras'] if a['aura']==expected)
            deadline=time.monotonic()+state['duration']/1000+3
            while time.monotonic()<deadline:
                c.drain(1)
            final=attributes(c.received);r['expired_attributes']=final
            assert final.get(9,before_attrs[9])==before_attrs[9],'Magic bonus failed natural rollback'
            assert final.get(16,before_attrs[16])==before_attrs[16],'HP snapshot failed natural rollback'
            r['magic_accuracy_verified']=False
            r['scope']='MP/maxmagic/maxHP/naturalrollback only;2557 magicaccuracy unresolved'
        c.game.send(struct.pack('<HI',1007,0x5803));assert c.wait(1010),'Connection lost'
        r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=c.errors if c else [])
    finally:
        if c:c.close()
        secrets.token_hex=original
        out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1

if __name__=='__main__':sys.exit(main())

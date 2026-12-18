"""Normal-request Taoist core acceptance. Run only in explicitly assigned WS window."""
from pathlib import Path
import argparse,json,secrets,struct,sys,traceback
BASE=Path(__file__).resolve().parent
sys.path.insert(0,str(BASE.parent))
from probe_skills import gm,inventory,spawn_owned_npc
from live_helpers import Checked as Tracked,learn_owned,learn_book_owned
from probe_archer_reactive import cast,hits
from probe_rogue_core import point_cast
def mp(events):
    return next((struct.unpack_from('<i',p,2)[0] for k,p in reversed(events) if k==79),None)
def equip(c,template):
    if any(i['template']==template and i['container']==0 for i in inventory(c.received)):return
    if not any(i['template']==template and i['container']!=0 for i in inventory(c.received)):
        gm(c,f'additem {template} 1')
    item=next(i for i in inventory(c.received) if i['template']==template and i['container']!=0)
    at=len(c.received);c.game.send(struct.pack('<HBBBB',44,item['container'],item['slot'],0,0));assert c.wait(129)
    assert any(k==129 for k,p in c.received[at:]),'No new equipment acknowledgement'
def material(c):return sum(i['dur'] for i in inventory(c.received) if i['template']==40103)
def main():
    p=argparse.ArgumentParser();p.add_argument('output',type=Path);p.add_argument('--skill',type=int,choices=[3020,3021,3028],required=True);p.add_argument('--window-confirmed',action='store_true');a=p.parse_args()
    assert a.window_confirmed,'Requires an explicit coordinated WS window'
    c=None;fixtures=set();report={'success':False,'skill':a.skill,'gui_verified':False,'owned_roles_only':True}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(4);report['role']=c.role;assert c.role!=192
        gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp');equip(c,99900003)
        if a.skill==3028:report['normal_book_learning']=learn_book_owned(c,30103,3028)
        else:learn_owned(c,a.skill,0)
        report['acknowledged_skill']=c.book[a.skill].copy()
        if a.skill==3028:
            # CRole::CastSpell consumes rune durability from default bag;
            # the legacy ConsumeOffHand column is not this native contract.
            gm(c,'additem 40103 1')
        at=len(c.received);gm(c,'jump sncs1');assert any(k==41 for k,p in c.received[at:]) or c.wait(41)
        c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5)
        assert not {o for o in c.actors if o>>28==0}-{c.role},'Foreign role'
        for _ in range(1 if a.skill==3028 else 2):fixtures.add(spawn_owned_npc(c,951))
        gm(c,'fullmp');c.drain(.2);before_mp=mp(c.received);before_material=material(c)
        assert before_mp is not None,'MP fixture lacks actual79 update'
        report['casting_skill']=c.book[a.skill].copy()
        at=len(c.received)
        if a.skill==3028:cast(c,a.skill,next(iter(fixtures)))
        else:point_cast(c,a.skill,*c.position)
        c.drain(3 if a.skill==3028 else 4)
        expected=30280 if a.skill==3028 else a.skill
        actual=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['spell']==expected and h['target'] in fixtures and h['delta']<0]
        report['hits']=actual
        assert {h['target'] for h in actual}==fixtures,'Missing actual normal-request damage'
        assert all(sum(h['target']==target for h in actual)==1 for target in fixtures),'Duplicate impact'
        if a.skill==3028:
            rank=report['casting_skill']['level'];assert rank in (0,1)
            expected_mp=1+rank # Actual spell_var3028 level0=1, level1=2.
            report['resource']={'mp_before':before_mp,'mp_after':mp(c.received),'expected_mp_cost':expected_mp,'material_before':before_material,'material_after':material(c)}
            assert before_mp-mp(c.received)==expected_mp,'Actual MP debit disagrees with acknowledged rank'
            assert before_material-material(c)==1,'Actual amulet not consumed by1'
            report['projectile_notifications']=[p.hex() for k,p in c.received[at:] if k==96 and len(p)>=10 and struct.unpack_from('<H',p,8)[0]==30280]
            assert report['projectile_notifications'],'Child30280 actual effect cue missing'
        else:
            retry=len(c.received);error=len(c.errors);point_cast(c,a.skill,*c.position,2);c.drain(.8)
            report['cooldown_errors']=c.errors[error:]
            assert report['cooldown_errors']==['Game returned error 1306'],report['cooldown_errors']
            assert not [h for h in hits(c.received[retry:]) if h['caster']==c.role and h['spell']==a.skill],'Cooldown rejection still dealt damage'
        c.game.send(struct.pack('<HI',1007,0x5801));assert c.wait(1010),'Connection lost'
        report['errors']=c.errors
        assert not c.errors if a.skill==3028 else c.errors==['Game returned error 1306']
        report['success']=True
    except Exception as exc:report.update(error=str(exc),traceback=traceback.format_exc(),errors=c.errors if c else [])
    finally:
        if c:
            for obj in fixtures:
                if obj not in c.dead:
                    try:gm(c,f'kill {obj}')
                    except Exception:pass
            c.close()
        secrets.token_hex=original;a.output.write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(report,ensure_ascii=True));return 0 if report['success'] else 1
if __name__=='__main__':raise SystemExit(main())

"""Owned Mage roots: real damage/projectile/field evidence, one fresh target."""
from pathlib import Path
import argparse,json,secrets,struct,sys,traceback
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent));sys.path.insert(0,str(HERE.parent/'Taoist'))
from live_helpers import Checked,learn_owned
from probe_skills import gm,inventory,spawn_owned_npc,wait_for_private_players
from probe_archer_reactive import cast,hits
from probe_archer_mines import jump
from fixtures import runtime_stamp,combat_landing

def main():
    p=argparse.ArgumentParser();p.add_argument('output',type=Path);p.add_argument('--spells',default='2531,2533,2534,2536,2537,2539,2540,2544,2545,2546,2549,2550,2551,2552,2553,2560');p.add_argument('--window-confirmed',action='store_true');a=p.parse_args()
    assert a.window_confirmed,'Requires shared WS window'
    c=None;fixtures=set();r={'success':False,'owned_roles_only':True,'gui_verified':False,'cases':[]}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        r.update(runtime_stamp())
        c=Checked(1);r['role']=c.role;assert c.role!=192
        gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp');gm(c,'god 1')
        gm(c,'additem 99900003 1')
        w=next(i for i in inventory(c.received) if i['template']==99900003 and i['container']!=0)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        gm(c,'jump sncs1');c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5);wait_for_private_players((c,))
        landing,terrain=combat_landing(c);r['combat_floor']=terrain;jump(c,*landing);c.drain(.5)
        for serial,sid in enumerate(map(int,a.spells.split(',')),1):
            # Learn AFTER scene sync, then assert the actual89/101/125 rank.
            # This avoids testing rank3 against hardcoded rank0 MP expectations.
            learn_owned(c,sid,0);gm(c,'fullhp');gm(c,'fullmp')
            target=spawn_owned_npc(c,951);fixtures.add(target);c.drain(.3)
            if sid==2530:
                tx,ty=c.actors[target];jump(c,tx,ty-32);c.drain(.5)
            at=len(c.received);errors=len(c.errors);cast(c,sid,target,serial);c.drain(7 if sid in (2534,2540,2530) else 3)
            ev=c.received[at:];actual=[h for h in hits(ev) if h['target']==target and h['caster']==c.role and h['delta']<0]
            case={'skill':sid,'book':c.book.get(sid),'target':target,'caster_position':c.position,'target_position':c.actors.get(target),'hits':actual,'errors':c.errors[errors:],
                  'combat':[{'id':k,'hex':b.hex()} for k,b in ev if k in (94,95,96,97,98,99,108,123,124)]}
            case['success']=bool(actual) and not case['errors'];r['cases'].append(case)
            a.output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf8')
            print(json.dumps({'skill':sid,'success':case['success'],'hits':len(actual),'errors':case['errors']}),flush=True)
            if target not in c.dead:gm(c,f'kill {target}')
            fixtures.discard(target)
        c.game.send(struct.pack('<HI',1007,0x5812));assert c.wait(1010)
        r['success']=all(x['success'] for x in r['cases'])
    except Exception as e:r.update(error=str(e),traceback=traceback.format_exc(),errors=c.errors if c else [])
    finally:
        if c:
            for target in fixtures:
                if target not in c.dead:
                    try:gm(c,f'kill {target}')
                    except Exception:pass
            c.close()
        secrets.token_hex=original;a.output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf8')
    return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

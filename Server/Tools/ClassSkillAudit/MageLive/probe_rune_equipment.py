"""Real weapon rune registration and normal save/login; no reroll claim."""
from pathlib import Path
import argparse,json,secrets,struct,sys,traceback
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent));sys.path.insert(0,str(HERE.parent/'Taoist'))
from live_helpers import Checked,learn_owned,equip_owned_weapon_rune
from probe_skills import gm,inventory,wait_for_private_players

def main():
    p=argparse.ArgumentParser();p.add_argument('output',type=Path);p.add_argument('--window-confirmed',action='store_true');a=p.parse_args();assert a.window_confirmed
    r=dict(success=False,cases=[],owned_roles_only=True,gui_verified=False,reroll_acquisition_verified=False);c=None
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        from fixtures import runtime_stamp
        r.update(runtime_stamp())
        c=Checked(1);r['role']=c.role;assert c.role!=192;gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp')
        gm(c,'additem 99900003 1');w=next(i for i in inventory(c.received) if i['template']==99900003 and i['container']!=0)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        gm(c,'jump sncs1');c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5);wait_for_private_players((c,))
        for skill,runes in ((2535,(3,)),(2550,(3,)),(2539,(2,)),(2540,(2,)),(2554,(1,2)),(2557,(1,2,3)),(2558,(1,2,3)),(2559,(1,2,3))):
            for rune in runes:
                learn_owned(c,skill,0)
                case=dict(skill=skill,rune=rune,fixture=equip_owned_weapon_rune(c,skill,rune));r['cases'].append(case)
                c.received.clear();c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,seconds=20);assert c.wait(1004)
                c.actors.clear();c.npcs.clear();c.dead.clear();c.received.clear();c.errors.clear();c.enter();c.drain(1)
                case['saved_book']=dict(c.book.get(skill,{}));assert c.book.get(skill,{}).get('rune')==rune,('Rune lost on normal relog',case)
                # A complete new skillbook, not the previous101 cache.
                assert any(k==18 for k,b in c.received),'No full saved skillbook'
                case['success']=True
        c.game.send(struct.pack('<HI',1007,0x5821));assert c.wait(1010);r['success']=True
    except Exception as e:r.update(error=str(e),traceback=traceback.format_exc(),errors=c.errors if c else [])
    finally:
        if c:c.close()
        secrets.token_hex=original;a.output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf8')
    print(json.dumps(r));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

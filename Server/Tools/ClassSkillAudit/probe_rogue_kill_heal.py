"""BattleContinuation heals a genuinely injured Rogue after a real pig kill."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory,spawn_owned_npc
from probe_archer_reactive import cast,hits
from probe_rogue_sacrifice import hp
def main():
    out=Path(sys.argv[1]);c=None;target=None;r={'success':False,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(2);r['role']=c.role;gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp')
        w=next(i for i in inventory(c.received) if i['template']==89900002)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        gm(c,'equiprune 1534 3');at=len(c.received);gm(c,'jump sncs1')
        assert any(k==41 for k,p in c.received[at:]) or c.wait(41)
        c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5)
        assert not {o for o in c.actors if o>>28==0}-{c.role},'Foreign role'
        target=spawn_owned_npc(c,1032);r['target']=target;r['template']=1032;r['attacks']=[]
        for n in range(45):
            before,maximum=hp(c);at=len(c.received);cast(c,1530,target,n+1);c.drain(1.6)
            events=c.received[at:];actual=hits(events);after,_=hp(c)
            r['attacks'].append({'hp_before':before,'hp_after':after,'hits':actual})
            if target in c.dead:
                assert any(h['caster']==c.role and h['target']==target and h['delta']<0 for h in actual),'Target not killed by actual attack'
                incoming=sum(h['delta'] for h in actual if h['target']==c.role and h['delta']<0)
                r['kill_healing']=after-before-incoming
                assert before<maximum,'No real missingHP before kill'
                assert r['kill_healing']==10,'Kill did not restore native rank3X2=10HP'
                break
        else:raise AssertionError('Owned pig not killed by45actualattacks')
        r['errors']=c.errors;assert not c.errors,c.errors;r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc())
    finally:
        if c:
            if target and target not in c.dead:
                try:gm(c,f'kill {target}')
                except Exception:pass
            c.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

"""Poison DOT keeps trigger condition alive for two true hits inside eventCD."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory,spawn_owned_npc
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import removed
def enhanced(events,role):
    return [a for a in auras(events,role) if a['aura']==17330]
def updates(events,role,instance):
    return [p for k,p in events if k==118 and struct.unpack_from('<I',p,2)[0]==role and struct.unpack_from('<I',p,8)[0]==instance]
def main():
    out=Path(sys.argv[1]);c=None;target=None;r={'success':False,'owned_roles_only':True,'gui_verified':False,'incoming_invincibility_fixture_only':True}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(2);r['role']=c.role;gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp');gm(c,'god')
        w=next(i for i in inventory(c.received) if i['template']==89900002)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        at=len(c.received);gm(c,'jump sncs1');assert any(k==41 for k,p in c.received[at:]) or c.wait(41)
        c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5)
        assert not {o for o in c.actors if o>>28==0}-{c.role},'Foreign role'
        target=spawn_owned_npc(c,2191);jump(c,*c.actors[target]);c.drain(.1);cast(c,1533,c.role,1);c.drain(.6)
        for n in range(35):
            at=len(c.received);cast(c,1530,target,n+2);c.drain(1.6)
            states=enhanced(c.received[at:],target)
            if states:break
        else:raise AssertionError('No natural enhanced poison proc')
        first=states[0];r['first']=first
        dot=next(a for a in auras(c.received[at:],target) if a['aura']==15304)
        marker=len(c.received)
        for n in range(2):cast(c,1530,target,n+50);c.drain(1.6)
        r['inside_hits']=[h for h in hits(c.received[marker:]) if h['caster']==c.role and h['target']==target and h['spell']==1530]
        assert len(r['inside_hits'])==2,'Missing true hits inside triggerCD'
        assert not removed(c.received[at:],target,dot['instance']),'Original owned poison condition was not still alive'
        assert not enhanced(c.received[marker:],target) and not updates(c.received[marker:],target,first['instance']),'Enhanced poison retriggered inside5swhile truly poisoned'
        c.drain(2.2);r['late_attempts']=[]
        for n in range(35):
            shot=len(c.received);cast(c,1530,target,n+60);c.drain(1.6)
            fresh=enhanced(c.received[shot:],target);changed=updates(c.received[shot:],target,first['instance'])
            r['late_attempts'].append({'hits':hits(c.received[shot:]),'new_states':fresh,'updates':len(changed)})
            if fresh or changed:break
        else:raise AssertionError('Enhanced poison did not naturally retrigger after eventCD')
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

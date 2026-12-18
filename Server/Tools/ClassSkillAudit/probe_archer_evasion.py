"""Retreat rune effects and saved Returning Wind trigger cooldown over real WS."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_archer_states import Timed,cast
from probe_skills import gm,inventory,spawn_owned_npc
from probe_archer_mines import jump
from probe_archer_reactive import auras
def main():
    out=Path(sys.argv[1]);rune=int(sys.argv[2]);c=None;fixtures=set();r={'success':False,'rune':rune,'gui_verified':False,'owned_roles_only':True}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    def target():
        obj=spawn_owned_npc(c,5218);fixtures.add(obj);return obj
    try:
        c=Timed();r['role']=c.role;gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp')
        weapon=next(i for i in inventory(c.received) if i['template']==99900070)
        c.game.send(struct.pack('<HBBBB',44,weapon['container'],weapon['slot'],0,0));assert c.wait(129)
        gm(c,f'equiprune 2056 {rune}');jump(c,29296,16688);c.drain(13)
        assert not [o for o in c.actors if o>>28==0 and o!=c.role],'Foreign role'
        baseline={p[2]:struct.unpack_from('<i',p,3)[0] for k,p in c.received if k==77 and p[2] in (18,19,21)}
        if rune==2:
            full=[a for a in auras(c.received,c.role) if a['aura']==20513][-1]
            t=target();at=len(c.received);cast(c,2041,t,c.actors[t],1);c.drain(.6)
            assert any(k==117 and struct.unpack_from('<I',p,6)[0]==full['instance'] for k,p in c.received[at:]),'Fixture did not consume full Focus'
        t=target();at=len(c.received);start=c.position;cast(c,2056,t,c.actors[t],2);c.drain(1)
        r['retreat']={'start':start,'end':c.position};assert start!=c.position,'No real retreat'
        if rune==3:
            assert any(s['aura']==20562 for s in auras(c.received[at:],c.role)),'Returning Wind cooldown display missing'
            for obj in tuple(fixtures):
                if obj not in c.dead:gm(c,f'kill {obj}')
            fixtures.clear()
            # Save and re-enter normally, within the15s trigger restriction.
            c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009);assert c.wait(1004);c.enter()
            t=target();second=len(c.received);cast(c,2056,t,c.actors[t],3);c.drain(2.2)
            assert any(k==96 and struct.unpack_from('<H',p,8)[0]==2056 for k,p in c.received[second:]),'Refreshed skill was not usable after re-entry'
            r['errors_before_third']=list(c.errors);assert not c.errors,c.errors
            t=target();third=len(c.received);err=len(c.errors);cast(c,2056,t,c.actors[t],4);c.drain(.6)
            r['post_save_rejection']=c.errors[err:]
            assert r['post_save_rejection']==['Game returned error 1306'],('Expected native cooldown rejection after recovery',r['post_save_rejection'])
            assert not any(k==96 and struct.unpack_from('<H',p,8)[0]==2056 for k,p in c.received[third:]),'Third cast unexpectedly succeeded'
        else:
            c.drain(3.5);states=auras(c.received[at:],c.role);r['states']=states
            if rune==2:assert any(s['aura']==20513 for s in states),'Clear Mind did not restore full souls'
            if rune in (1,4):
                ident=20560 if rune==1 else 20564;state=next(s for s in states if s['aura']==ident)
                assert state['duration']==(2000 if rune==1 else 3000)
                attrs=[21] if rune==1 else [18,19];r['attributes']={}
                for attr in attrs:
                    values=[struct.unpack_from('<i',p,3)[0] for k,p in c.received[at:] if k==77 and p[2]==attr]
                    r['attributes'][attr]=values;assert values and values[-1]==baseline[attr],('No attribute rollback',attr,values,baseline)
                    assert max(values)>baseline[attr] if rune==1 else min(values)<baseline[attr]
        c.game.send(struct.pack('<HI',1007,0x12345678));assert c.wait(1010),'Skill flow disconnected'
        r['errors']=c.errors
        if rune!=3:assert not r['errors'],r['errors']
        r['success']=True
    except Exception as exc:
        r.update(error=str(exc),traceback=traceback.format_exc())
        if c:
            r['errors']=c.errors
            r['recent']=[{'id':k,'hex':p.hex()} for k,p in c.received[-70:] if k in (9,93,94,95,96,97,99,108,116,117)]
    finally:
        if c:
            for obj in fixtures:
                if obj not in c.dead:
                    try:gm(c,f'kill {obj}')
                    except Exception:pass
            c.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

"""Dragon Steed real rider state, expiry, accepted-cast dismount and buffs."""
from pathlib import Path
import json,secrets,struct,sys,time,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_reactive import cast,auras
from probe_rogue_core import attributes,removed
def main():
    out=Path(sys.argv[1]);rune=int(sys.argv[2]);natural=len(sys.argv)>3 and sys.argv[3]=='natural';c=None
    r={'success':False,'rune':rune,'natural':natural,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(5);r['role']=c.role;gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp')
        w=next(i for i in inventory(c.received) if i['template']==99900100)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        if rune:gm(c,f'equiprune 1212 {rune}')
        base=attributes(c.received);at=len(c.received);started=time.monotonic();cast(c,1212,c.role);c.drain(1)
        state=next(a for a in auras(c.received[at:],c.role) if a['aura']==12120+rune);r['rider']=state
        assert state['duration']==10000 and all(attributes(c.received)[a]==base[a]-3 for a in (18,19)),'Actual rider speed/duration wrong'
        if natural:c.drain(10)
        else:cast(c,1206,c.role,2);c.drain(1.5)
        assert removed(c.received[at:],c.role,state['instance']),'Rider did not exit'
        post=attributes(c.received);r['post']=post;r['states']=auras(c.received[at:],c.role)
        assert any(a['aura']==12126+rune and a['duration']==10000 for a in r['states']),'Real exit chase state missing'
        if rune==1:
            assert post[7]==base[7]+25+4,'Rider attack boost missing'
            assert (post[18],post[19])==(base[18]-5,base[19]-7),'Enhanced exit speed wrong'
        elif rune==2:assert post[34]==base[34]+1400,'Rescue resistance missing'
        else:assert all(post[a]==base[a]-2 for a in (18,19)),'Exit chase speed wrong'
        c.drain(5)
        if rune==1:assert attributes(c.received)[7]==base[7]+4,'Attack boost did not expire'
        elif rune==2:assert attributes(c.received)[34]==base[34],'Rescue resistance did not roll back'
        c.drain(6);assert all(attributes(c.received)[a]==base[a] for a in (18,19)),'Chase speed did not roll back'
        if not natural and rune==0:
            c.drain(max(0,36-(time.monotonic()-started)))
            mark=len(c.received);cast(c,1212,c.role,3);c.drain(1)
            assert any(a['aura']==12120 for a in auras(c.received[mark:],c.role)),'Early exit did not reduce real40second cooldown by5seconds'
        r['errors']=c.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=c.errors if c else [])
    finally:
        if c:c.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

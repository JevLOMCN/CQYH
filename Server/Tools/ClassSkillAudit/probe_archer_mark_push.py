"""Real targeted marks and authoritative knockback on two owned players."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
def main():
    out=Path(sys.argv[1]);rune=int(sys.argv[2]);r={'success':False,'rune':rune,'gui_verified':False,'owned_roles_only':True};c=v=None
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(3);v=Tracked(6);r.update(archer=c.role,victim=v.role)
        for who,level,weaponid in ((c,60,99900070),(v,59,99900199)):
            gm(who,f'level {level}');gm(who,'fullhp');gm(who,'fullmp');gm(who,'pk 3')
            weapon=next(i for i in inventory(who.received) if i['template']==weaponid)
            who.game.send(struct.pack('<HBBBB',44,weapon['container'],weapon['slot'],0,0));assert who.wait(129)
        if rune:
            for sid in (2044,2046):gm(c,f'equiprune {sid} {rune}')
        jump(c,29328,16688);jump(v,29328,16592);c.drain(9);v.drain(.1)
        r["fixture_positions"]={"caster":c.position,"target":v.position}
        assert not [o for who in (c,v) for o in who.actors if o>>28==0 and o not in (c.role,v.role)],'Foreign player'
        at=len(c.received);cast(c,2044,v.role);c.drain(.6);v.drain(.1)
        r['mark_states']=auras(c.received[at:],v.role)
        assert any(s['aura']==20440+rune for s in r['mark_states']),'Mark missing'
        if rune==1:assert any(s['aura']==20444 for s in r['mark_states']),'Chain slow missing'
        if rune==3:assert any(s['aura']==20445 for s in r['mark_states']),'Daze missing'
        start=v.position;at=len(c.received);cast(c,2046,v.role,2);c.drain(2);v.drain(.1)
        r['push']={'start':start,'end':v.position,'hits':hits(c.received[at:]),'states':auras(c.received[at:],v.role),
          'movement':[p.hex() for k,p in v.received if k==49 and struct.unpack_from('<I',p,2)[0]==v.role]}
        assert start!=v.position,'No authoritative knockback'
        #20462 is deliberately hidden on both WS views; its protection needs a
        # second attacker's independent cooldown, not an impossible116 assertion.
        if rune==2:assert any(s['aura']==20461 for s in r['push']['states']),'Wind slow missing'
        r['errors']=c.errors+v.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:
        r.update(error=str(exc),traceback=traceback.format_exc())
        if c:r['recent']=[{'id':k,'hex':p.hex()} for k,p in c.received[-100:] if k in (49,77,97,116,117,118)]
    finally:
        for who in (v,c):
            if who:who.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

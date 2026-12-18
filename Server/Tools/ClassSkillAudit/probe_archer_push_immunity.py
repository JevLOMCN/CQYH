"""A second owned attacker exercises the hidden ten-second push immunity."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump
from probe_archer_reactive import cast,hits

def main():
    out=Path(sys.argv[1]);players=[]
    r={'success':False,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex
    secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        for job in (3,3,0):players.append(Tracked(job))
        c,d,v=players;r['roles']=[p.role for p in players]
        for who,level in ((c,60),(d,60),(v,55)):
            gm(who,f'level {level}');gm(who,'fullhp');gm(who,'fullmp');gm(who,'pk 3')
            if who!=v:
                bow=next(i for i in inventory(who.received) if i['template']==99900070)
                who.game.send(struct.pack('<HBBBB',44,bow['container'],bow['slot'],0,0));assert who.wait(129)
        jump(c,29328,16688);jump(d,29360,16688);jump(v,29328,16592)
        c.drain(9)
        for who in players:who.drain(.3)
        assert not {oid for who in players for oid in who.actors if oid>>28==0}-set(r['roles']),'Foreign role'
        start=len(v.received);cast(c,2046,v.role);c.drain(2);v.drain(.1)
        first=[p for k,p in v.received[start:] if k==49 and struct.unpack_from('<I',p,2)[0]==v.role]
        assert first,'Initial push failed'
        r['initial_push']=[p.hex() for p in first]
        jump(d,v.position[0],v.position[1]+64);d.drain(.1)
        start=len(v.received);at=len(d.received);cast(d,2046,v.role);d.drain(2);v.drain(.1)
        r['second_hits']=hits(d.received[at:])
        assert any(h['caster']==d.role and h['target']==v.role and h['spell']==2046 and h['delta']<0 for h in r['second_hits']),'Independent second shot did not actually hit'
        blocked=[p for k,p in v.received[start:] if k==49 and struct.unpack_from('<I',p,2)[0]==v.role]
        assert not blocked,'Hidden immunity allowed a second native push within10s'
        c.drain(11);v.drain(.1)
        jump(v,29328,16592);jump(c,29328,16688);c.drain(.1)
        start=len(v.received);cast(c,2046,v.role,3);c.drain(2);v.drain(.1)
        final=[p for k,p in v.received[start:] if k==49 and struct.unpack_from('<I',p,2)[0]==v.role]
        r['expired_push']=[p.hex() for p in final];assert final,'Push immunity did not expire'
        r['errors']=[e for who in players for e in who.errors];assert not r['errors'],r['errors']
        r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc())
    finally:
        for who in reversed(players):who.close()
        secrets.token_hex=original
        out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

"""Real Kick hit, rank push and inscription target behavior on owned players."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import removed
def main():
    out=Path(sys.argv[1]);rune=int(sys.argv[2]);players=[]
    r={'success':False,'rune':rune,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(2);players.append(c);v=Tracked(0);players.append(v)
        if rune==1:players.append(Tracked(0))
        r['roles']=[a.role for a in players]
        for a in players:
            gm(a,'level 60' if a==c else 'level 59');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3')
        weapon=next(i for i in inventory(c.received) if i['template']==89900002)
        c.game.send(struct.pack('<HBBBB',44,weapon['container'],weapon['slot'],0,0));assert c.wait(129)
        gm(c,f'equiprune 1536 {rune}');jump(c,29328,16688);jump(v,29328,16656)
        # Native actors can occupy the push corridor. Select a visible clear
        # corridor instead of altering collision rules or deleting world NPCs.
        c.drain(.2)
        occupied={pos for oid,pos in c.actors.items() if oid not in r['roles']}
        anchor=next((x for x in (29328,29360,29296,29392,29264) if not any((x,y) in occupied for y in range(16528,16849,32))),None)
        assert anchor is not None,'No clear owned test corridor'
        jump(c,anchor,16688);jump(v,anchor,16656)
        if len(players)==3:jump(players[2],anchor,16720)
        c.drain(9)
        for a in players[1:]:a.drain(.05)
        assert not {oid for a in players for oid in a.actors if oid>>28==0}-set(r['roles']),'Foreign role'
        occupied={pos for oid,pos in c.actors.items() if oid not in r['roles']}
        anchor=next((x for x in (anchor,29360,29296,29392,29264) if not any((x,y) in occupied for y in range(16528,16849,32))),None)
        assert anchor is not None,'Push corridor became occupied'
        jump(c,anchor,16688);jump(v,anchor,16656)
        if len(players)==3:jump(players[2],anchor,16720)
        c.drain(.1);v.drain(.05)
        r['attempts']=[]
        for n in range(30 if rune==3 else 1):
            if n:
                jump(v,anchor,16656);c.drain(1.7);v.drain(.05)
            at=len(c.received);vt=len(v.received);start=v.position
            cast(c,1536,v.role,n+1);c.drain(2);v.drain(.1)
            actual=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['spell']==1536]
            pushes=[p.hex() for k,p in v.received[vt:] if k==49 and struct.unpack_from('<I',p,2)[0]==v.role]
            states=auras(c.received[at:],v.role)
            r['attempts'].append({'hits':actual,'start':start,'end':v.position,'push_packets':pushes,'states':states,'caster_position':c.position,'errors':c.errors,'other_actors':{str(oid):pos for oid,pos in c.actors.items() if oid not in r['roles']},'packets':[{'id':k,'hex':p.hex()} for k,p in c.received[at:] if k in (93,94,95,96,97,98,99,108)]})
            assert any(h['target']==v.role for h in actual),'Front target lacked real Kick settlement'
            if rune==2:assert any(h['target']==v.role and h['delta']<0 for h in actual),'Ignore-defense rune produced no real damage'
            assert pushes and v.position!=start,'Kick did not cause native forced movement'
            assert max(abs(a-b) for a,b in zip(start,v.position))<=128,'Rank3 pushed further than4grids'
            if rune==1:assert any(h['target']==players[2].role for h in actual),'Surrounding rune missed rear target'
            if rune==3:
                assert not any(a['aura'] in (15331,49160) for a in auras(c.received[at:],c.role)),'SoulBinding incorrectly controlled its caster'
                status=next((a for a in states if a['aura']==15331),None)
                if not status:continue
                assert status['duration']==3000,'SoulBinding ignored nativeX3 duration'
                c.drain(3.2);v.drain(.05)
                assert removed(v.received[vt:],v.role,status['instance']),'Walk-only status failed to expire'
            break
        else:raise AssertionError('No natural SoulBinding proc in30successful attacks')
        r['errors']=[e for a in players for e in a.errors];assert not r['errors'],r['errors']
        r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc())
    finally:
        for a in reversed(players):a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

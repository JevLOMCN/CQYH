"""Real incoming attacks against guard / night veil on two owned actors."""
from pathlib import Path
import json,secrets,struct,sys,time,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump
def cast(c,spell,target,serial=1):
    pos=c.actors.get(target,c.position);c.game.send(struct.pack('<HHBBIHHH',34,spell,serial,1,target,*pos,0))
def auras(events,role):
    return [{'aura':struct.unpack_from('<H',p,6)[0],'instance':struct.unpack_from('<I',p,8)[0],
      'caster':struct.unpack_from('<I',p,12)[0],'duration':struct.unpack_from('<I',p,16)[0]}
      for k,p in events if k==116 and struct.unpack_from('<I',p,2)[0]==role]
def hits(events):
    return [{'caster':struct.unpack_from('<I',p,2)[0],'spell':struct.unpack_from('<H',p,6)[0],
      'target':struct.unpack_from('<I',p,13)[0],'delta':struct.unpack_from('<i',p,17)[0]}
      for k,p in events if k==97]
def main():
    out=Path(sys.argv[1]);skill=int(sys.argv[2]);rune=int(sys.argv[3]);r={'success':False,'skill':skill,'rune':rune,'owned_roles_only':True,'gui_verified':False};c=v=None
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(3);v=Tracked(6);r.update(archer=c.role,attacker=v.role)
        for who,level,weaponid in ((c,60,99900070),(v,59,99900199)):
            gm(who,f'level {level}');gm(who,'fullhp');gm(who,'fullmp');gm(who,'pk 3')
            weapon=next(i for i in inventory(who.received) if i['template']==weaponid)
            who.game.send(struct.pack('<HBBBB',44,weapon['container'],weapon['slot'],0,0));assert who.wait(129)
        if rune:gm(c,f'equiprune {skill} {rune}')
        jump(c,29296,16688);jump(v,29392,16688);c.drain(5.5);v.drain(.1)
        assert not [o for who in (c,v) for o in who.actors if o>>28==0 and o not in (c.role,v.role)],'Foreign role'
        at=len(c.received);cast(c,skill,c.role);c.drain(.55)
        cast(v,3201,c.role);v.drain(.7);c.drain(.1)
        if skill==2058:
            states=auras(c.received[at:],c.role);r['states_before_attack']=states
            invisible=next(s for s in states if s['aura']==20583)
            assert invisible['caster']==c.role and 1400<=invisible['duration']<=1500
            # Attack while still invisible; no forced state deletion.
            mark=len(c.received);cast(c,2041,v.role,2);c.drain(.55)
            r['attack_break']=[p.hex() for k,p in c.received[mark:] if k==117 and struct.unpack_from('<I',p,6)[0]==invisible['instance']]
            assert r['attack_break'],'Attacking did not break invisibility'
            c.drain(2);v.drain(.1)
        else:
            c.drain(2);v.drain(.1)
            for serial in (2,3,4):
                if any(s['aura']==10364 for s in auras(c.received[at:],v.role)):break
                cast(v,3201,c.role,serial);v.drain(1.2);c.drain(.1)
            r['states']=auras(c.received[at:],c.role);r['counter_states']=auras(c.received[at:],v.role)
            assert any(s['aura']==20520+rune for s in r['states'])
            counter=[h for h in hits(c.received[at:]) if h['spell']==20521+rune and h['caster']==c.role and h['target']==v.role]
            assert counter,'No player-only counterattack'
            assert any(s['aura']==10364 for s in r['counter_states']),'Counterattack did not prevent running'
        r['hits']=hits(c.received[at:]);r['all_states']=auras(c.received[at:],c.role)
        r['attributes']=[{'attribute':p[2],'value':struct.unpack_from('<i',p,3)[0]} for k,p in c.received[at:] if k==77]
        r['errors']=c.errors+v.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:
        r.update(error=str(exc),traceback=traceback.format_exc())
        if c:r['recent_combat']=[{'id':k,'hex':p.hex()} for k,p in c.received[-100:] if k in (93,94,95,96,97,99,116,117,118,77)]
    finally:
        for who in (v,c):
            if who:who.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

"""Real multi-target damage, including Arrow Rain's soul exclusion."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory,spawn_owned_npc
from probe_archer_reactive import cast,auras,hits
def main():
    out=Path(sys.argv[1]);skill=int(sys.argv[2]);rune=int(sys.argv[3]);c=None;fixtures=set()
    r={'success':False,'skill':skill,'rune':rune,'gui_verified':False,'owned_roles_only':True}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(3);r['role']=c.role;gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp')
        weapon=next(i for i in inventory(c.received) if i['template']==99900070)
        c.game.send(struct.pack('<HBBBB',44,weapon['container'],weapon['slot'],0,0));assert c.wait(129)
        if skill==2054:gm(c,'learnspell 2054 0')
        if rune:gm(c,f'equiprune {skill} {rune}')
        mark=len(c.received);gm(c,'jump sncs1');assert any(k==41 for k,p in c.received[mark:]) or c.wait(41)
        c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(13)
        assert not [o for o in c.actors if o>>28==0 and o!=c.role],'Foreign role'
        for _ in range(4 if rune==1 and skill==2045 else 3):
            fixtures.add(spawn_owned_npc(c,5218))
        r['fixtures']=sorted(fixtures);at=len(c.received);cast(c,skill,min(fixtures));c.drain(3)
        r['hits']=hits(c.received[at:]);damaged={h['target'] for h in r['hits'] if h['spell']==skill and h['caster']==c.role and h['delta']<0}
        assert fixtures<=damaged,('Not all in-range fixture targets hit',fixtures-damaged)
        if skill==2045 and rune==3:
            assert not any(h['spell'] in (20430,20511) for h in r['hits']),'Arrow Rain triggered excluded passive'
            full=[a for a in auras(c.received[:at],c.role) if a['aura']==20513];assert full,'Fixture did not hold four souls'
            assert not any(k==117 and struct.unpack_from('<I',p,6)[0]==full[-1]['instance'] for k,p in c.received[at:]),'Arrow Rain consumed Focus souls'
        r['errors']=c.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc())
    finally:
        if c:
            for target in fixtures:
                if target not in c.dead:
                    try:gm(c,f'kill {target}')
                    except Exception:pass
            c.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

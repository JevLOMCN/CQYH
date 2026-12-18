"""Two actual NPC hits and native projection cue through each learned root."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory,spawn_owned_npc
from probe_archer_reactive import hits
from probe_rogue_core import point_cast,attributes

def main():
    out=Path(sys.argv[1]);skill=int(sys.argv[2]);c=None;fixtures=set();r={'success':False,'skill':skill,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(0);r['role']=c.role;gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp');gm(c,'additem 99900002 1')
        w=next(i for i in inventory(c.received) if i['template']==99900002 and i['container']!=0)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        gm(c,f'learnspell {skill} 0');gm(c,'jump sncs1');c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5)
        assert not {o for o in c.actors if o>>28==0}-{c.role},'Foreign role'
        for _ in range(2):fixtures.add(spawn_owned_npc(c,951))
        at=len(c.received);point_cast(c,skill,*c.position);c.drain(3)
        r['hits']=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['spell']==skill and h['target'] in fixtures and h['delta']<0]
        assert {h['target'] for h in r['hits']}==fixtures,'Awakened root did not hit both actual NPCs'
        assert all(sum(h['target']==target for h in r['hits'])==1 for target in fixtures),'Awakened damage duplicated'
        r['projection_packets']=[p.hex() for k,p in c.received[at:] if k==96 and struct.unpack_from('<H',p,8)[0]==10450]
        if skill==1045:assert r['projection_packets'],'Actual projection10450 cue missing'
        c.game.send(struct.pack('<HI',1007,0x5801));assert c.wait(1010),'Awakened skill disconnected player'
        r['errors']=c.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=c.errors if c else [])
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

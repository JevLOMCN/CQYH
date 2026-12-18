"""Observe real extra-arrow targets on owned players or exact NPC fixtures."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory,spawn_owned_npc
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
from catalog import rows
IDS={0:(20571,20572),1:(20538,20539,20540),2:(20541,20543),3:(20532,20533)}
def main():
    out=Path(sys.argv[1]);rune=int(sys.argv[2]);group=len(sys.argv)>3 and sys.argv[3]=='group'
    r={'success':False,'rune':rune,'multi_target':group,'gui_verified':False,'owned_roles_only':True};c=v=None;fixtures=set()
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(3);r['archer']=c.role;gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp');gm(c,'pk 3')
        weapon=next(i for i in inventory(c.received) if i['template']==99900070)
        c.game.send(struct.pack('<HBBBB',44,weapon['container'],weapon['slot'],0,0));assert c.wait(129)
        if rune:gm(c,f'equiprune 2057 {rune}')
        if group:
            mark=len(c.received);gm(c,'jump sncs1');assert any(k==41 for k,p in c.received[mark:]) or c.wait(41)
            c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5)
            if '--cleanup-known-orphan' in sys.argv:
                orphan=268511146
                assert c.npcs.get(orphan,{}).get('template')==5218 and orphan in c.actors,'Known failed-fixture orphan not present'
                r['cleaned_orphan_from_failed_role494']=orphan;gm(c,f'kill {orphan}');c.drain(.5)
            for _ in range(1+len(IDS[rune])):
                fixtures.add(spawn_owned_npc(c,5218))
            target=min(fixtures);expected=set(fixtures)-{target}
        else:
            jump(c,29296,16688)
            v=Tracked(0);r['victim']=v.role;gm(v,'level 59');gm(v,'fullhp');gm(v,'pk 3');jump(v,29392,16688);target=v.role;expected={v.role}
        c.drain(5.5)
        if v:v.drain(.1)
        assert not [o for o in c.actors if o>>28==0 and o not in (c.role,v.role if v else c.role)],'Foreign role'
        at=len(c.received);cast(c,2057,c.role);c.drain(.55);cast(c,2041,target,2);c.drain(2)
        r['states']=auras(c.received[at:],c.role);r['hits']=hits(c.received[at:])
        r['arrows']=[h for h in r['hits'] if h['caster']==c.role and h['spell'] in IDS[rune]]
        var=next(x for x in rows('spell_var.txt') if x.get('ID')=='2057' and x.get('RuneSlotID')==str(rune) and x.get('Level')=='3')
        duration=next(int(var['Value'+str(i)]) for i in range(1,13) if var['Variable'+str(i)]=='X1');r['expected_duration']=duration
        assert any(s['aura']==20570+rune and s['duration']==duration for s in r['states']),'Rapid state missing/wrong duration'
        assert {h['spell'] for h in r['arrows']}==set(IDS[rune]),'Extra arrow count/skill mismatch'
        assert {h['target'] for h in r['arrows']}==expected,('Wrong target preference',expected,r['arrows'])
        assert all(h['delta']<0 for h in r['arrows']),'Extra arrow caused no real damage'
        r['errors']=c.errors+(v.errors if v else []);assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:
        r.update(error=str(exc),traceback=traceback.format_exc())
        if c:r['recent']=[{'id':k,'hex':p.hex()} for k,p in c.received[-100:] if k in (94,96,97,116,117,118)]
    finally:
        if c:
            for target in fixtures:
                if target not in c.dead:
                    try:gm(c,f'kill {target}')
                    except Exception:pass
        for who in (v,c):
            if who:who.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

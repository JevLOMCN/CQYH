"""Real player pulse damage, follow position, expiry, armor and bleeding."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import removed

def main():
    out=Path(sys.argv[1]);rune=int(sys.argv[2]);c=v=None;r={'success':False,'rune':rune,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex
    secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(2);v=Tracked(0);r.update(rogue=c.role,victim=v.role)
        for who,level in ((c,60),(v,59)):
            gm(who,f'level {level}');gm(who,'fullhp');gm(who,'fullmp');gm(who,'pk 3')
        weapon=next(i for i in inventory(c.received) if i['template']==89900002)
        c.game.send(struct.pack('<HBBBB',44,weapon['container'],weapon['slot'],0,0));assert c.wait(129)
        gm(c,f'equiprune 1547 {rune}');jump(c,29328,16688);jump(v,29328,16656);c.drain(9);v.drain(.1)
        assert not {o for who in (c,v) for o in who.actors if o>>28==0}-{c.role,v.role},'Foreign role'
        at=len(c.received);cast(c,1547,c.role);c.drain(3);v.drain(.1)
        state=next(a for a in auras(c.received[at:],c.role) if a['aura']==15470+rune);r['state']=state
        r['hits']=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['target']==v.role and h['spell']==15470 and h['delta']<0]
        assert len(r['hits'])>=2,('No repeated actual blade damage',r['hits'])
        assert state['duration']==(11000 if rune==1 else 8000)
        if rune==3:
            r['bleed']=[a for a in auras(c.received[at:],v.role) if a['aura']==15474]
            assert r['bleed'],'No bleed status'
        if rune==1:
            jump(c,29328,16816);at_far=len(c.received);c.drain(1.2)
            r['far_hits']=[h for h in hits(c.received[at_far:]) if h['spell']==15470 and h['target']==v.role]
            assert not r['far_hits'],'Blades stayed at old position'
            jump(v,c.position[0],c.position[1]-32);at_near=len(c.received);c.drain(1.8)
            r['new_center_hits']=[h for h in hits(c.received[at_near:]) if h['spell']==15470 and h['target']==v.role and h['delta']<0]
            assert r['new_center_hits'],'Blades did not follow caster'
        c.drain(state['duration']/1000)
        if rune==3:
            r['bleed_ticks']=[struct.unpack_from('<i',p,16)[0] for k,p in c.received[at:] if k==119 and struct.unpack_from('<HII',p,6)==(15474,c.role,v.role)]
            assert sum(t<0 for t in r['bleed_ticks'])>=2,('Bleed did not inflict periodic HP damage',r['bleed_ticks'])
            assert any(t < -20 for t in r['bleed_ticks']),'Bleed attack coefficient was lost; only flat4 per stack remains'
            r['stack_updates']=[p.hex() for k,p in c.received[at:] if k==118]
            assert r['stack_updates'],'Bleed never stacked despite repeated hits'
        assert removed(c.received[at:],c.role,state['instance']),'Blades did not naturally expire'
        after=len(c.received);c.drain(1.3)
        assert not [h for h in hits(c.received[after:]) if h['spell']==15470 and h['caster']==c.role],'Pulse continued after expiry'
        r['errors']=c.errors+v.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc())
    finally:
        for who in (v,c):
            if who:who.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

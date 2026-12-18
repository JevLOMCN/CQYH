"""Actual arrival damage / moving fire fields, tile uniqueness and expiry."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump,missiles
from probe_archer_reactive import auras,hits
from probe_rogue_core import point_cast,removed

def walk(c,x,y):c.game.send(struct.pack('<HHH',17,y,x));c.drain(.9)
def main():
    out=Path(sys.argv[1]);rune=int(sys.argv[2]);c=v=None
    r={'success':False,'rune':rune,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(2);v=Tracked(0);r['roles']=[c.role,v.role]
        for a in (c,v):
            gm(a,'level 60' if a==c else 'level 59');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3')
        w=next(i for i in inventory(c.received) if i['template']==89900002)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        gm(c,f'equiprune 1537 {rune}');jump(c,29328,16688);jump(v,29360,16624);c.drain(9);v.drain(.1)
        assert not {o for a in (c,v) for o in a.actors if o>>28==0}-{c.role,v.role},'Foreign role'
        at=len(c.received);start=c.position;point_cast(c,1537,start[0],start[1]-64);c.drain(1.5);v.drain(.05)
        assert c.position!=start,'Actual Blink position unchanged';r['arrival']=c.position
        if rune==1:
            r['hits']=[h for h in hits(c.received[at:]) if h['spell']==15370 and h['caster']==c.role and h['target']==v.role]
            assert r['hits'] and r['hits'][0]['delta']<0,'Calamity arrival area did not actually hit nearby enemy'
        else:
            state=next(a for a in auras(c.received[at:],c.role) if a['aura']==15371)
            assert state['duration']==6000 and state['caster']==c.role
            assert not [m for m in missiles(c.received[at:],c.role) if m['template']==15370],'Stationary caster generated fire'
            x,y=c.position
            for px,py in ((x,y+32),(x,y+64),(x,y+32)):walk(c,px,py)
            fields=[m for m in missiles(c.received[at:],c.role) if m['template']==15370];r['fields']=fields
            assert fields,'Moving FirePath produced no actual fields'
            assert len({tuple(m['xy']) for m in fields})==len(fields),'Same owner/grid fire stacked'
            assert all(m['lifetime_frames']==96 for m in fields),'Field did not have six-second native lifetime'
            jump(v,*fields[0]['xy']);c.drain(2.2);v.drain(.05)
            r['hits']=[h for h in hits(c.received[at:]) if h['spell']==15371 and h['target']==v.role and h['delta']<0]
            assert r['hits'],'Actual fire tile did not damage a legal enemy'
            assert removed(c.received[at:],c.role,state['instance']),'FirePath state did not expire'
            c.drain(6.5);v.drain(.05);end=len(c.received);c.drain(1.3)
            assert not any(h['spell']==15371 and h['target']==v.role for h in hits(c.received[end:])),'Fire damage continued beyond field lifetime'
        r['errors']=c.errors+v.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:
        r.update(error=str(exc),traceback=traceback.format_exc(),errors=(c.errors if c else [])+(v.errors if v else []))
        if c:r['recent']=[{'id':k,'hex':p.hex()} for k,p in c.received[-90:] if k in (44,46,47,49,94,96,97,116,117,123)]
    finally:
        for a in (v,c):
            if a:a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

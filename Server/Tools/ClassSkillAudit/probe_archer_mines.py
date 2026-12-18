"""Two owned actors: native trap placement, walking trigger and slow field."""
from pathlib import Path
import json,secrets,struct,sys,time,traceback
from probe_skills import Tracked,gm,inventory
def jump(c,x,y,scene=None):
    nx,ny=x*4,y*4;prefix=f'{scene} 0 ' if scene is not None else ''
    gm(c,f'jump {prefix}{round((nx-131072+ny)/1.4142)} {round((ny-nx+131072)/1.4142)}')
def cast(c,pos):c.game.send(struct.pack('<HHBBIHHH',34,2047,1,1,0,*pos,0))
def missiles(events,owner):
    return [{'object':struct.unpack_from('<I',p,4)[0],'template':struct.unpack_from('<H',p,12)[0],
             'xy':struct.unpack_from('<HH',p,14),'lifetime_frames':struct.unpack_from('<H',p,20)[0]}
            for k,p in events if k==123 and struct.unpack_from('<I',p,8)[0]==owner]
def main():
    out=Path(sys.argv[1]);rune=int(sys.argv[2]);r={'success':False,'rune':rune,'gui_verified':False,'owned_roles_only':True};c=v=None
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(3);v=Tracked(0);r.update(caster=c.role,victim=v.role)
        for who,lvl in ((c,60),(v,59)):
            gm(who,f'level {lvl}');gm(who,'fullhp');gm(who,'fullmp');gm(who,'pk 3')
        weapon=next(i for i in inventory(c.received) if i['template']==99900070)
        c.game.send(struct.pack('<HBBBB',44,weapon['container'],weapon['slot'],0,0));assert c.wait(129)
        if rune:gm(c,f'equiprune 2047 {rune}')
        jump(c,29296,16688);jump(v,c.position[0]+96,c.position[1]);c.drain(5.5);v.drain(.1)
        assert not [o for who in (c,v) for o in who.actors if o>>28==0 and o not in (c.role,v.role)],'Foreign player in fixture area'
        r['victim_start']=v.position;mark=len(c.received);cast(c,v.position);c.drain(1);r['placed']=missiles(c.received[mark:],c.role)
        placed=[m for m in r['placed'] if m['template']==20470+rune]
        assert len(placed)==5 and len({tuple(m['xy']) for m in placed})==5,('Five distinct traps missing',placed)
        assert all(m['lifetime_frames']==480 for m in placed)
        if rune==2:
            # Blade's one-grid cell must overlap exactly; diagonal grid
            # quantization can put the first cell beside the prepared actor.
            first=placed[0];jump(v,*first['xy']);c.drain(5.5);v.drain(.1)
            r['blade_fixture_position']=v.position
        # Place a real hostile owned actor on the firing path before the cast.
        # This exercises collision through normal skill use without GM damage.
        at=mark;v.drain(.1);c.drain(6);v.drain(.1)
        events=c.received[at:];r['walk_end']=v.position
        owned_sources={c.role}|{m['object'] for m in missiles(c.received[mark:],c.role)}
        r['combat_packets']=[p.hex() for k,p in c.received[mark:] if k==97]
        r['hits']=[{'caster':struct.unpack_from('<I',p,2)[0],'spell':struct.unpack_from('<H',p,6)[0],'delta':struct.unpack_from('<i',p,17)[0],'flags':struct.unpack_from('<H',p,25)[0]} for k,p in events if k==97 and struct.unpack_from('<I',p,2)[0] in owned_sources and struct.unpack_from('<I',p,13)[0]==v.role]
        r['fields']=missiles(c.received[mark:],c.role)
        r['slow_states']=[{'template':struct.unpack_from('<H',p,6)[0],'duration_ms':struct.unpack_from('<I',p,16)[0]} for k,p in c.received[mark:] if k==116 and struct.unpack_from('<I',p,2)[0]==v.role]
        assert r['hits'],'Trap did not produce a real hit'
        if rune<2:
            assert any(m['template']==20473+rune for m in r['fields']),'No follow-up slow field'
            assert any(s['template']==20470+rune for s in r['slow_states']),'No real slow state'
        else:
            assert len(r['hits'])>=2,'Blade did not repeat damage'
            assert not r['slow_states'],'Blade must not slow'
        r['errors']=c.errors+v.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc())
    finally:
        for who in (v,c):
            if who:who.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

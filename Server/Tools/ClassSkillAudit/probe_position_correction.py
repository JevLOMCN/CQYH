"""Natural overlap resolution must reach the actual WS client as message44."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,spawn_owned_npc

def main():
    out=Path(sys.argv[1]);c=None;owned=set()
    r={'success':False,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex
    secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(3);r['role']=c.role
        mark=len(c.received);gm(c,'jump sncs1')
        assert any(k==41 for k,p in c.received[mark:]) or c.wait(41)
        c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5)
        obj=spawn_owned_npc(c,5218);owned.add(obj);x,y=c.actors[obj]
        nx,ny=x*4,y*4
        mark=len(c.received)
        gm(c,f'jump 174 0 {round((nx-131072+ny)/1.4142)} {round((ny-nx+131072)/1.4142)}')
        r['overlap_position']=c.position
        c.drain(9)
        corrections=[p for k,p in c.received[mark:] if k==44 and struct.unpack_from('<I',p,2)[0]==c.role]
        r['corrections']=[{'hex':p.hex(),'position':struct.unpack_from('<HH',p,6),'heading':struct.unpack_from('<H',p,12)[0],'state':p[14]} for p in corrections]
        assert corrections,'Native overlap resolution never reached WS44'
        r['end_position']=c.position
        assert c.position!=r['overlap_position'],'WS44 did not change authoritative tracked position'
        assert c.position==tuple(r['corrections'][-1]['position'])
        assert all(len(p)==15 for p in corrections)
        r['errors']=c.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc())
    finally:
        if c:
            for obj in owned:
                try:gm(c,f'kill {obj}')
                except Exception:pass
            c.close()
        secrets.token_hex=original
        out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

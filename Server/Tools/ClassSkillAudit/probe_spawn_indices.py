"""Observe every renumbered NPC at the same authored coordinates over WS."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm
def main():
    out=Path(sys.argv[1]);c=None;r={'success':False,'gui_verified':False,'owned_roles_only':True,'observed':[]}
    manifest=json.loads(Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129\archer-spawn-index-candidate\manifest.json').read_text(encoding='utf-8'))
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(6);r['role']=c.role;gm(c,'level 60');gm(c,'god 1')
        for point in manifest['point_changes']:
            x,y,z=(v/1024 for v in point['native_position']);a=round((x-131072+y)/1.4142);b=round((y-x+131072)/1.4142)
            mark=len(c.received);old=c.scene;gm(c,f"jump {point['map']} 0 {a} {b}")
            if old!=point['map']:
                assert any(k==41 for k,p in c.received[mark:]) or c.wait(41),'No scene handshake'
                c.game.send(struct.pack('<HH',642,0));assert c.wait(39)
            c.drain(.65);assert c.scene==point['map']
            # Same-map nearby visits can retain an actor without another60.
            # Tracked removes actors on62/63, so require current visibility and
            # the original point's neighborhood, not stale metadata alone.
            found=[oid for oid,pos in c.actors.items() if c.npcs.get(oid,{}).get('template')==point['npc']
              and abs(pos[0]-x/4)<=256 and abs(pos[1]-y/4)<=256]
            assert found,('Renumbered NPC missing',point)
            r['observed'].append({'map':point['map'],'template':point['npc'],'point_id':point['new_id'],'objects':found})
        r['errors']=c.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc())
    finally:
        if c:c.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

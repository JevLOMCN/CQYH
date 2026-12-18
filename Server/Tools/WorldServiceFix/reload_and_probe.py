"""Use the supported debug-GM reload entry, then verify actual NPC feedback."""
import sys,secrets,json,struct,traceback
from pathlib import Path
from probe_services import Client,gm,visit,dialog
result={'success':False,'gui_verified':False,'owned_disposable_role_only':True};c=None
original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
try:
    c=Client('rl',class_id=6);result['role']=c.role
    gm(c,'reload all');c.drain(15)
    gm(c,'level 60');visit(c,6126,147);result['forge_dialog']=dialog(c)
    assert '<#UI:EquipRemake>' in ''.join(dialog(c)),result['forge_dialog']
    mark=len(c.received);c.game.send(struct.pack('<Hii',198,0,0));assert c.wait(293)
    result['unaffordable_completion']=[p.hex() for k,p in c.received[mark:] if k==293]
    result['errors']=c.errors;result['success']=True
except Exception as exc:result.update(error=str(exc),traceback=traceback.format_exc(),errors=c.errors if c else [])
finally:
    if c:c.close()
    secrets.token_hex=original;Path(sys.argv[1]).write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8')
print(json.dumps(result,ensure_ascii=True));sys.exit(0 if result['success'] else 1)

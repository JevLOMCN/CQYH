"""Normal WS turning controls front/back Critical inscription comparison."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
def turn(c,heading):c.game.send(struct.pack('<HHI',16,heading,0));c.drain(.2)
def main():
    out=Path(sys.argv[1]);behind=sys.argv[2]=='behind';c=v=None
    r={'success':False,'behind':behind,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(2);v=Tracked(0);r['roles']=[c.role,v.role]
        for a in (c,v):gm(a,'level 60' if a==c else 'level 59');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3')
        w=next(i for i in inventory(c.received) if i['template']==89900002)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        gm(c,'equiprune 1531 2');jump(c,29328,16688);jump(v,29328,16656);c.drain(9);v.drain(.1)
        assert not {o for a in (c,v) for o in a.actors if o>>28==0}-{c.role,v.role},'Foreign role'
        # Force an observable normal turn first, then let a real basic attack
        # establish the actual native caster-to-target heading (no guessed enum).
        turn(c,0);cast(c,1530,v.role,1);c.drain(1.6);v.drain(.1)
        headings=[struct.unpack_from('<H',p,8)[0] for k,p in c.received if k==50 and struct.unpack_from('<I',p,2)[0]==c.role]
        assert headings,'Caster heading not observable through real WS50'
        heading=headings[-1];desired=heading if behind else (heading+4096)%8192
        cast(c,1538,c.role,2);c.drain(1.6)
        turn(v,(desired+2048)%8192);turn(v,desired);c.drain(.1)
        observed=[struct.unpack_from('<H',p,8)[0] for k,p in c.received if k==50 and struct.unpack_from('<I',p,2)[0]==v.role]
        assert observed and observed[-1]==desired,'Victim normal turn did not reach authoritative heading'
        r['headings']={'caster':heading,'victim':observed[-1]}
        at=len(c.received);cast(c,1930,v.role,3);c.drain(1.7);v.drain(.1)
        r['hits']=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['target']==v.role and h['spell']==1930]
        assert r['hits'] and r['hits'][0]['delta']<0,'Critical did not actually damage'
        r['states']=auras(c.received[at:],c.role);cue=[a for a in r['states'] if a['aura']==15311]
        if behind:assert len(cue)==1 and cue[0]['duration']==1500 and cue[0]['caster']==c.role,'Behind-only extra/afterimage missing'
        else:assert not cue,'Front Critical incorrectly activated backstab'
        r['errors']=c.errors+v.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc())
    finally:
        for a in (v,c):
            if a:a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

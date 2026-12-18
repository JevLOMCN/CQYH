"""Two/three real Thrust uses, WS350, exhaustion, serial recharge and save."""
from pathlib import Path
import json,secrets,struct,sys,time,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump
from probe_archer_reactive import cast,hits
def counts(events):
    return [{'count':p[6],'ms':struct.unpack_from('<I',p,10)[0]} for k,p in events if k==350 and len(p)==14 and struct.unpack_from('<H',p,2)[0]==1204]
def main():
    out=Path(sys.argv[1]);rune=int(sys.argv[2]);saved=len(sys.argv)>3 and sys.argv[3]=='saved';c=v=None
    r={'success':False,'rune':rune,'saved':saved,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(5);v=Tracked(0);r['roles']=[c.role,v.role]
        for a,level in ((c,60),(v,59)):
            gm(a,f'level {level}');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3')
        w=next(i for i in inventory(c.received) if i['template']==99900100)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        gm(c,f'equiprune 1204 {rune}');jump(c,29328,16688);jump(v,29328,16656);c.drain(9);v.drain(.1)
        assert not {o for a in (c,v) for o in a.actors if o>>28==0}-{c.role,v.role},'Foreign role'
        maximum=3 if rune==1 else 2;assert counts(c.received)[-1]['count']==maximum,'Initial actual charge UI state wrong'
        at=len(c.received);started=time.monotonic();r['uses']=[]
        for n in range(maximum):
            shot=len(c.received);cast(c,1204,v.role,n+1);c.drain(1.7);v.drain(.05)
            actual=[h for h in hits(c.received[shot:]) if h['caster']==c.role and h['spell']==1204 and h['target']==v.role and h['delta']<0]
            r['uses'].append(actual);assert actual,'Consecutive charged Thrust was rejected or did not hit'
            assert counts(c.received[shot:])[-1]['count']==maximum-n-1,'Actual consumed charge count wrong'
        offline=0
        if saved:
            mark=len(c.received);leaving=time.monotonic();c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009);assert c.wait(1004);c.enter();c.drain(1.1);offline=time.monotonic()-leaving
            r['saved_elapsed']=time.monotonic()-started;r['saved_counts']=counts(c.received[mark:])
            assert r['saved_elapsed']<10,'Save fixture exceeded first real recharge interval'
            assert r['saved_counts'] and r['saved_counts'][-1]['count']==0,'Logout restored spent charges'
        mark=len(c.received);err=len(c.errors);cast(c,1204,v.role,10);c.drain(.7)
        r['expected_empty_rejection']=c.errors[err:];assert r['expected_empty_rejection']==['Game returned error 1306'],'Empty charges did not reject normally'
        assert not any(h['caster']==c.role and h['spell']==1204 for h in hits(c.received[mark:])),'Empty charge dealt damage'
        c.drain(max(0,11.3+offline-(time.monotonic()-started)));r['recharged']=counts(c.received)[-1]
        assert r['recharged']['count']==1 and 0<r['recharged']['ms']<10000,'Recharge restored more than one use or lost sequential queue'
        mark=len(c.received);cast(c,1204,v.role,11);c.drain(1.7)
        assert any(h['caster']==c.role and h['spell']==1204 and h['target']==v.role and h['delta']<0 for h in hits(c.received[mark:])),'Recovered charge could not attack'
        assert counts(c.received[mark:])[-1]['count']==0
        r['errors']=c.errors+v.errors;assert r['errors']==['Game returned error 1306'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=(c.errors if c else [])+(v.errors if v else []))
    finally:
        for a in (v,c):
            if a:a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

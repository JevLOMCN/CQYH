"""Use actual starter books, then cast their own learned skill entrances."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_reactive import cast,auras,hits
from probe_archer_mines import jump
from probe_rogue_core import removed

def main():
    out=Path(sys.argv[1]);mode=sys.argv[2];c=v=None;r={'success':False,'mode':mode,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(5);v=Tracked(0);r['roles']=[c.role,v.role]
        for a,level in ((c,60),(v,59)):
            gm(a,f'level {level}');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3')
        w=next(i for i in inventory(c.received) if i['template']==99900100)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        book,skill=(30006,1215) if mode=='dragon' else (30106,1219)
        gm(c,f'additem {book} 1');item=next(i for i in inventory(c.received) if i['template']==book)
        at=len(c.received);c.game.send(struct.pack('<HBB',45,item['container'],item['slot']));c.drain(1)
        assert not any(i['template']==book for i in inventory(c.received)),'Actual book was not consumed'
        r['book_consumed']=True
        jump(c,29328,16688);jump(v,29328,16656);c.drain(9);v.drain(.1)
        assert not {o for a in (c,v) for o in a.actors if o>>28==0}-{c.role,v.role},'Foreign role'
        mark=len(c.received)
        if mode=='dragon':
            gm(c,'equiprune 1208 3') # Advanced skill is learned; basic must retain its own source.
            c.game.send(struct.pack('<HH',33,skill));c.drain(1)
            state=next(a for a in auras(c.received[mark:],c.role) if a['aura']==12080)
            cast(c,1200,v.role,2);c.drain(1.6)
            r['hits']=hits(c.received[mark:])
            assert any(h['caster']==c.role and h['target']==v.role and h['spell']==1607 and h['delta']<0 for h in r['hits']),'Actual basic Dragon entrance did not select1607'
            assert not any(h['caster']==c.role and h['spell'] in (1602,12080) for h in r['hits']),'Basic inherited advanced rune damage'
            assert removed(c.received[mark:],c.role,state['instance']),'Basic readiness was not consumed'
        else:
            cast(c,skill,v.role);c.drain(1.6);r['hits']=hits(c.received[mark:])
            assert any(h['caster']==c.role and h['target']==v.role and h['spell']==1219 and h['delta']<0 for h in r['hits']),'Actual basic Thrust dealt no damage'
        r['success_notifications']=[e for e in c.errors if e=='Game returned error 9473']
        r['errors']=[e for e in c.errors+v.errors if e!='Game returned error 9473'];assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=(c.errors if c else [])+(v.errors if v else []))
    finally:
        for a in (v,c):
            if a:a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

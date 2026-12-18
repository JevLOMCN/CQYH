"""Actual parry/heal and close ranged attack exclusion on owned players."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_reactive import cast,auras,hits
from probe_archer_mines import jump
from probe_rogue_core import attributes
from probe_rogue_sacrifice import hp

def main():
    out=Path(sys.argv[1]);mode=sys.argv[2];c=v=None;r={'success':False,'mode':mode,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(5);v=Tracked(5);r['roles']=[c.role,v.role]
        for a,level in ((c,59),(v,60)):
            gm(a,f'level {level}');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3')
            w=next(i for i in inventory(a.received) if i['template']==99900100)
            a.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert a.wait(129)
        rune=2 if mode=='heal' else 1 if mode=='gold' else 0;gm(c,f'equiprune 1213 {rune}')
        jump(c,29328,16688);jump(v,29328,16656);c.drain(9);v.drain(.1)
        assert not {o for a in (c,v) for o in a.actors if o>>28==0}-{c.role,v.role},'Foreign role'
        if mode=='ranged':
            cast(c,1213,c.role);c.drain(1);at=len(v.received);cast(v,1218,c.role);v.drain(1.5);c.drain(.1)
            actual=[h for h in hits(v.received[at:]) if h['caster']==v.role and h['target']==c.role and h['spell']==1218 and h['delta']<0]
            lower=40+attributes(v.received)[6]*2-attributes(c.received)[3];r['hits']=actual;r['minimum']=lower
            assert len(actual)==1 and -actual[0]['delta']>=lower,'Adjacent ranged Roar was incorrectly parried'
        else:
            def sweep(serial):
                v.game.send(struct.pack('<HH',33,1203));v.drain(.25)
                at=len(v.received);cast(v,1200,c.role,serial);v.drain(1.4);c.drain(.05)
                result=[h for h in hits(v.received[at:]) if h['caster']==v.role and h['target']==c.role and h['spell']==1600]
                v.game.send(struct.pack('<HH',33,1203));v.drain(.25)
                assert len(result)==1 and result[0]['delta']<0,'Actual parryable Sweep missing'
                return result[0],v.received[at:]
            if mode=='heal':
                for n in range(1,21):
                    sweep(n)
                    if hp(c)[1]-hp(c)[0]>=170:break
                assert hp(c)[1]-hp(c)[0]>=150,'Heal fixture lacks real missing HP'
                v.drain(6);c.drain(.05)
            cast(c,1213,c.role);c.drain(1);r['samples']=[]
            for serial in range(20,23):
                before=hp(c)[0];health_at=len(c.received);a=attributes(v.received);b=attributes(c.received)
                h,events=sweep(serial);loss=-h['delta']
                extra=50 if any(s['aura']==13051 for s in auras(events,v.role)) else 0
                upper=(15+a[7]*6500//10000-b[2]+extra)*(10000+a.get(35,0))//10000
                limit=upper*(4000 if rune==1 else 6000)//10000+1
                r['samples'].append({'hit':h,'maximum':limit,'hp_before':before,'hp_after':hp(c)[0]})
                assert loss<=limit,'Parry did not reduce actual close attack to authored fraction'
                if mode=='heal':
                    dots=sum(-struct.unpack_from('<i',p,16)[0] for k,p in c.received[health_at:] if k==119 and struct.unpack_from('<I',p,12)[0]==c.role and struct.unpack_from('<i',p,16)[0]<0)
                    r['samples'][-1]['dot_loss']=dots
                    assert 45<=hp(c)[0]-before+loss+dots<=47,'Tiger actual HP restoration missing'
        r['errors']=c.errors+v.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=(c.errors if c else [])+(v.errors if v else []))
    finally:
        for a in (v,c):
            if a:a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

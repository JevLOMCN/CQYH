"""Compare actual consumed slow HP potions before and during Scorch."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
from probe_rogue_sacrifice import hp

def drink(c):
    item=next(i for i in inventory(c.received) if i['template']==301)
    c.game.send(struct.pack('<HBB',45,item['container'],item['slot']))

def main():
    out=Path(sys.argv[1]);c=v=None
    r={'success':False,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(2);v=Tracked(0);r['roles']=[c.role,v.role]
        for a in (c,v):
            gm(a,'level 60' if a==c else 'level 59');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3')
        w=next(i for i in inventory(c.received) if i['template']==89900002)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        gm(c,'equiprune 1535 3');gm(v,'additem 301 1')
        jump(c,29328,16688);jump(v,29328,16656);c.drain(9);v.drain(.1)
        assert not {o for a in (c,v) for o in a.actors if o>>28==0}-{c.role,v.role},'Foreign role'
        r['preparation']=[]
        for n in range(40):
            if hp(v)[1]-hp(v)[0]>=120:break
            at=len(c.received);cast(c,1530,v.role,n+1);c.drain(1.6);v.drain(.05)
            r['preparation']+=hits(c.received[at:])
        assert hp(v)[1]-hp(v)[0]>=120,'Actual injury preparation failed'
        before=hp(v)[0];drink(v);v.drain(3);c.drain(.05)
        baseline=hp(v)[0]-before;r['baseline_healing']=baseline
        assert 19<=baseline<=22,'Ordinary consumed potion did not restore native20HP'
        gm(v,'additem 301 1')
        cast(c,1538,c.role,80);c.drain(1.6)
        at=len(c.received);cast(c,1931,v.role,81);c.drain(.7);v.drain(.05)
        assert any(a['aura']==15353 for a in auras(c.received[at:],v.role)),'Scorch absent'
        start=len(v.received);before=hp(v)[0];drink(v);v.drain(3);c.drain(.05)
        damage=sum(-struct.unpack_from('<i',p,16)[0] for k,p in v.received[start:] if k==119 and struct.unpack_from('<I',p,12)[0]==v.role and struct.unpack_from('<i',p,16)[0]<0)
        damage+=sum(-h['delta'] for h in hits(v.received[start:]) if h['target']==v.role and h['delta']<0)
        recovery=hp(v)[0]-before+damage
        r.update(burn_damage=damage,burn_healing=recovery,errors=c.errors+v.errors)
        assert 9<=recovery<=12 and recovery<baseline,'Scorch did not halve actual slow-potion healing'
        assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc())
    finally:
        for a in (v,c):
            if a:a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

"""Naturally triggered Hunting modifies consumed slow HP and MP potions."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
from probe_rogue_sacrifice import hp

def mp(c):
    current=next(struct.unpack_from('<i',p,2)[0] for k,p in reversed(c.received) if k==79)
    maximum=next(struct.unpack_from('<i',p,3)[0] for k,p in reversed(c.received) if k==77 and p[2]==17)
    return current,maximum
def drink(c,template):
    item=next(i for i in inventory(c.received) if i['template']==template)
    c.game.send(struct.pack('<HBB',45,item['container'],item['slot']))
def active(c,template):
    states={}
    for k,p in c.received:
        if k==116 and struct.unpack_from('<I',p,2)[0]==c.role:
            states[struct.unpack_from('<I',p,8)[0]]=struct.unpack_from('<H',p,6)[0]
        elif k==117 and struct.unpack_from('<I',p,2)[0]==c.role:states.pop(struct.unpack_from('<I',p,6)[0],None)
    return template in states.values()
def main():
    out=Path(sys.argv[1]);c=v=None;r={'success':False,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(2);v=Tracked(6);r['roles']=[c.role,v.role]
        for a,item in ((c,89900002),(v,99900199)):
            gm(a,'level 60' if a==c else 'level 59');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3')
            w=next(i for i in inventory(a.received) if i['template']==item)
            a.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert a.wait(129)
        gm(c,'equiprune 1531 4');jump(c,29328,16688);jump(v,29328,16656);c.drain(9);v.drain(.1)
        assert not {o for a in (c,v) for o in a.actors if o>>28==0}-{c.role,v.role},'Foreign role'
        for n in range(12):
            if hp(c)[1]-hp(c)[0]>=110:break
            cast(v,3201,c.role,n+1);v.drain(1.9);c.drain(.05)
        assert hp(c)[1]-hp(c)[0]>=110,'Real injury preparation failed'
        gm(c,'additem 301 1');before=hp(c)[0];drink(c,301);c.drain(3)
        r['baseline_hp']=hp(c)[0]-before;assert 19<=r['baseline_hp']<=22
        gm(c,'additem 301 1');gm(c,'additem 401 1')
        cast(c,1542,c.role,40);c.drain(2.1)
        cast(c,1541,v.role,41);c.drain(2.1)
        cast(c,1538,c.role,42);c.drain(1.6)
        r['mp_before_hunt']=mp(c);assert mp(c)[1]-mp(c)[0]>=45,'Actual spells did not spend enough MP'
        r['attempts']=[]
        for n in range(60):
            skill=1930 if active(c,15310) else 1530
            at=len(c.received);cast(c,skill,v.role,(n+50)&255);c.drain(1.6);v.drain(.05)
            r['attempts'].append({'skill':skill,'hits':hits(c.received[at:]),'states':auras(c.received[at:],c.role)})
            if active(c,15312):break
        else:raise AssertionError('Hunting did not proc naturally')
        before=hp(c)[0];drink(c,301);c.drain(3);r['boosted_hp']=hp(c)[0]-before
        before=mp(c)[0];drink(c,401);c.drain(3);r['boosted_mp']=mp(c)[0]-before
        assert 29<=r['boosted_hp']<=32 and r['boosted_hp']>r['baseline_hp'],'Hunting did not boost actual HP potion'
        assert 44<=r['boosted_mp']<=47,'Hunting did not boost actual MP potion'
        r['errors']=c.errors+v.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=(c.errors if c else [])+(v.errors if v else []))
    finally:
        for a in (v,c):
            if a:a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

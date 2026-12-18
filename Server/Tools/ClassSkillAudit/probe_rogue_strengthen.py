"""Learned strengthening passives: real enemy mark and actual slow potion."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import attributes,removed
from probe_rogue_sacrifice import hp

def drink(c):
    item=next(i for i in inventory(c.received) if i['template']==301)
    c.game.send(struct.pack('<HBB',45,item['container'],item['slot']))

def main():
    out=Path(sys.argv[1]);mode=sys.argv[2];c=v=None;r={'success':False,'mode':mode,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(2);v=Tracked(3 if mode=='stealth' else 0);r['roles']=[c.role,v.role]
        for a,item in ((c,89900002),(v,99900070 if mode=='stealth' else 99900002)):
            gm(a,'level 60' if a==c or mode=='stealth' else 'level 59');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3')
            if a==c or mode=='stealth':
                w=next(i for i in inventory(a.received) if i['template']==item)
                a.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert a.wait(129)
        jump(c,29328,16688);jump(v,29456 if mode=='stealth' else 29328,16688 if mode=='stealth' else 16656);c.drain(9);v.drain(.1)
        assert not {o for a in (c,v) for o in a.actors if o>>28==0}-{c.role,v.role},'Foreign role'
        if mode=='stealth':
            base=attributes(c.received);at=len(c.received);cast(v,2044,c.role,1);v.drain(.6);c.drain(.05)
            mark=next(a for a in auras(c.received[at:],c.role) if a['aura']==20440 and a['caster']==v.role);r['enemy_mark']=mark
            shot=len(c.received);cast(c,1532,c.role,2);c.drain(.4);v.drain(.05)
            states=auras(c.received[shot:],c.role);r['states']=states
            guaranteed=next(a for a in states if a['aura']==17320);resistance=next(a for a in states if a['aura']==17321)
            assert guaranteed['duration']==1000 and resistance['duration']==3000
            assert removed(c.received[shot:],c.role,mark['instance']),'Rank3native100percent enhancement did not clear real enemy mark'
            r['resistance_during']=attributes(c.received)[34];assert r['resistance_during']==base[34]+1500,'Shadow cloak did not grant actual resistance'
            assert any(a['aura']==15320 for a in states),'Enhanced mark removal did not permit ordinary Stealth'
            c.drain(1.2);assert removed(c.received[shot:],c.role,guaranteed['instance']),'Guaranteed one-second invisibility failed to expire'
            c.drain(2.2);assert removed(c.received[shot:],c.role,resistance['instance']),'Shadow cloak did not expire'
            assert attributes(c.received)[34]==base[34],'Shadow cloak resistance did not roll back'
        else:
            for n in range(40):
                if hp(v)[1]-hp(v)[0]>=110:break
                cast(c,1530,v.role,n+1);c.drain(1.6);v.drain(.05)
            assert hp(v)[1]-hp(v)[0]>=110,'Real injury preparation failed'
            gm(v,'additem 301 1');before=hp(v)[0];drink(v);v.drain(3);c.drain(.05)
            r['baseline_healing']=hp(v)[0]-before;assert 19<=r['baseline_healing']<=22
            gm(v,'additem 301 1');at=len(c.received);cast(c,1533,c.role,50);c.drain(.6)
            r['attempts']=[]
            for n in range(40):
                shot=len(c.received);cast(c,1530,v.role,n+51);c.drain(1.6);v.drain(.05)
                states=auras(c.received[shot:],v.role);r['attempts'].append({'hits':hits(c.received[shot:]),'states':states})
                found=[a for a in states if a['aura']==17330 and a['caster']==c.role]
                if found:break
            else:raise AssertionError('Learned1733never triggered from real naturally crippled target')
            state=found[0];r['enhanced_poison']=state;assert state['duration']==10000
            marker=len(c.received)
            for n in range(2):cast(c,1530,v.role,n+100);c.drain(1.6);v.drain(.05)
            assert not any(a['aura']==17330 for a in auras(c.received[marker:],v.role)),'Enhanced poison ignored five-second triggerCD'
            updates=[struct.unpack_from('<I',p,17)[0] for k,p in c.received[marker:] if k==118 and struct.unpack_from('<I',p,2)[0]==v.role and struct.unpack_from('<I',p,8)[0]==state['instance'] and struct.unpack_from('<H',p,6)[0]==17330]
            r['within_cooldown_refreshes']=updates;assert not updates,'Enhanced poison refreshed its existing state inside five-second triggerCD'
            before=hp(v)[0];drink(v);v.drain(3);c.drain(.05);r['reduced_healing']=hp(v)[0]-before
            assert 13<=r['reduced_healing']<=16 and r['reduced_healing']<r['baseline_healing'],'Actual slow potion ignored native30percent reduction'
            c.drain(5);v.drain(.05);assert removed(c.received[at:],v.role,state['instance']),'Enhanced poison did not expire'
        r['errors']=c.errors+v.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=(c.errors if c else [])+(v.errors if v else []))
    finally:
        for a in (v,c):
            if a:a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

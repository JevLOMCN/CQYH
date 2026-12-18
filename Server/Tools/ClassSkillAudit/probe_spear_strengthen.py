"""Actual Thrust defense loss/rollback and natural strengthened Hook effects."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import attributes,removed
from probe_rogue_sacrifice import hp
def main():
    out=Path(sys.argv[1]);mode=sys.argv[2];c=v=None;r={'success':False,'mode':mode,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(5);v=Tracked(0);r['roles']=[c.role,v.role]
        for a,level in ((c,60),(v,59)):
            gm(a,f'level {level}');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3')
        w=next(i for i in inventory(c.received) if i['template']==99900100)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        gm(c,f'learnspell {1304 if mode=="armor" else 1305} 3')
        if mode=='hook':gm(c,'equiprune 1205 1')
        jump(c,29328,16688);jump(v,29328,16656);c.drain(9);v.drain(.1)
        assert not {o for a in (c,v) for o in a.actors if o>>28==0}-{c.role,v.role},'Foreign role'
        at=len(c.received)
        if mode=='armor':
            base=attributes(v.received);cast(c,1204,v.role);c.drain(1.6);v.drain(.1)
            state=next(a for a in auras(c.received[at:],v.role) if a['aura']==13040);r['state']=state;r['base']=base;r['broken']=attributes(v.received)
            for a in (2,3):assert r['broken'][a]==max(0,(base[a]-10)*9000//10000),'Thrust armor snapshot wrong'
            assert any(h['spell']==1204 and h['target']==v.role and h['delta']<0 for h in hits(c.received[at:])), 'No actual Thrust hit'
            c.drain(4);v.drain(.1);assert removed(c.received[at:],v.role,state['instance'])
            assert all(attributes(v.received)[a]==base[a] for a in (2,3)),'Armor did not roll back'
        else:
            stack=0;double=False;bonus=False;updates=[]
            for serial in range(1,46):
                shot=len(c.received);cast(c,1200,v.role,serial);c.drain(1.4);v.drain(.05)
                for k,p in c.received[shot:]:
                    value=None
                    if k==116 and struct.unpack_from('<I',p,2)[0]==v.role and struct.unpack_from('<H',p,6)[0]==12050:value=p[20]
                    elif k==118 and struct.unpack_from('<I',p,2)[0]==v.role and struct.unpack_from('<H',p,6)[0]==12050:value=p[12]
                    if value is not None:
                        if value-stack>=2:double=True
                        updates.append(value);stack=value
                bonus=bonus or any(a['aura']==13051 for a in auras(c.received[at:],c.role))
                if double and bonus:break
                assert hp(v)[0]>150,'Owned target HP budget exhausted'
                if stack==5 and not double:c.drain(6);v.drain(.05);stack=0
            r.update(stacks=updates,double=double,bonus=bonus,states=auras(c.received[at:],c.role),hits=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['spell']==1200 and h['target']==v.role])
            assert double and any(a['aura']==13050 for a in r['states']),'Natural double Rend never occurred'
            assert bonus and any(-h['delta']>=50 for h in r['hits']),'Five-stack actual bonus damage missing'
            assert max(updates)==5,'Rend did not preserve max five layers'
        r['errors']=c.errors+v.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=(c.errors if c else [])+(v.errors if v else []))
    finally:
        for a in (v,c):
            if a:a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

"""Actual ordinary attack and toggle-to-body entrance on owned players."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory,wait_for_private_players
from probe_archer_reactive import cast,auras,hits
from probe_archer_mines import jump
from probe_rogue_core import attributes

MODES={'stab':(1033,1431),'moon':(1034,1432),'fire':(1036,1433),'sun':(1038,1434),'explosion':(1042,1435),'thunder':(1049,1437),'dragon':(1050,1450),'basic-fire':(1043,1436),'basic-moon':(1051,1451)}
def main():
    out=Path(sys.argv[1]);mode=sys.argv[2];rune=int(sys.argv[3]) if len(sys.argv)>3 else 0;actors=[];c=v=None;r={'success':False,'mode':mode,'rune':rune,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        for lv in (60,59):
            a=Tracked(0);actors.append(a);gm(a,f'level {lv}');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3');gm(a,'additem 99900002 1')
            w=next(i for i in inventory(a.received) if i['template']==99900002 and i['container']!=0)
            a.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert a.wait(129),'Actual weapon not equipped'
        c,v=actors;r['roles']=[c.role,v.role];jump(c,29328,16688);jump(v,29328,16656);c.drain(9);v.drain(.1)
        assert c.scene==v.scene and v.role in c.actors,'Combat fixture not actually visible together'
        r['visibility_wait_seconds']=wait_for_private_players(actors)
        r['attributes']=[attributes(a.received) for a in actors];r['positions']=[a.position for a in actors]
        at=len(c.received)
        if mode!='normal':
            root,body=MODES[mode]
            if mode in ('basic-fire','basic-moon'):gm(c,f'learnspell {root} 0')
            gm(c,f'equiprune {root} {rune}');c.game.send(struct.pack('<HH',33,root));c.drain(1)
            r['states']=auras(c.received[at:],c.role)
        for serial in range(1,4):
            cast(c,1030,v.role,serial);c.drain(1.5);v.drain(.1)
            if serial==1:r['target_after_first']=attributes(v.received)
        if mode=='thunder':
            c.drain(10);v.drain(.1)
            r['target_final']=attributes(v.received)
            r['target_states']=auras(c.received[at:],v.role)
        r['hits']=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['target']==v.role]
        r['packets']=[{'id':k,'hex':p.hex()} for k,p in c.received[at:] if k in (93,94,95,96,97,98,99,116,117,118)]
        if mode=='normal':assert len([h for h in r['hits'] if h['delta']<0])>=3,'Ordinary adjacent armed attacks failed actual damage'
        else:assert any(h['spell']==body and h['delta']<0 for h in r['hits']),'Enabled mode did not reach its actual attack body'
        if mode in ('explosion','thunder','dragon','basic-fire'):
            assert sum(h['spell']==body for h in r['hits'])==1,'One-shot preparation was not consumed exactly once'
        if mode=='thunder':
            field=any(h['spell'] in (10490,10491,10493) and h['delta']<0 for h in r['hits'])
            assert field==(rune!=2),'Thunder field presence did not match actual inscription'
            assert r['target_after_first'][19]==r['attributes'][1][19]+(4 if rune==1 else 3),'Thunder slow movement interval incorrect'
            assert r['target_final'][19]==r['attributes'][1][19],'Thunder slow did not roll back after natural expiry'
        c.game.send(struct.pack('<HI',1007,0x5820));assert c.wait(1010),'Combat skill disconnected player'
        r['errors']=[e for a in actors for e in a.errors];assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=[e for a in actors for e in a.errors])
    finally:
        for a in reversed(actors):a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({k:v for k,v in r.items() if k!='packets'},ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

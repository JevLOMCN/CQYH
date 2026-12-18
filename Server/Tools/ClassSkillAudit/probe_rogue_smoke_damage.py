"""Ordinary/corrosive cloud damage comparison and passive Suffocation ticks."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory,spawn_owned_npc
from probe_archer_mines import jump
from probe_archer_reactive import auras,hits,cast
from probe_rogue_core import point_cast,attributes

def main():
    out=Path(sys.argv[1]);mode=sys.argv[2];c=None;fixtures=set()
    r={'success':False,'mode':mode,'owned_roles_only':True,'gui_verified':False,'incoming_invincibility_fixture_only':True}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(2);r['role']=c.role;gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp');gm(c,'god')
        w=next(i for i in inventory(c.received) if i['template']==89900002)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        at=len(c.received);gm(c,'jump sncs1');assert any(k==41 for k,p in c.received[at:]) or c.wait(41)
        c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5)
        assert not {o for o in c.actors if o>>28==0}-{c.role},'Foreign role'
        r['stats']=attributes(c.received);r['samples']=[]
        for rune in ((1,) if mode=='suffocation' else (0,2)):
            gm(c,f'equiprune 1542 {rune}');target=spawn_owned_npc(c,2191);fixtures.add(target)
            r['npc']={'template':2191,'pattern':2521,'defense':20,'max_hp':1050,'agility':15}
            x,y=c.actors[target];jump(c,x,y+32);c.drain(.2)
            at=len(c.received);point_cast(c,1542,*c.position,10+rune);c.drain(1.6)
            if mode=='suffocation':
                c.drain(6.5)
                actual=[h for h in hits(c.received[at:]) if h['spell']==15422 and h['target']==target and h['delta']<0]
                r['ticks']=actual;assert len(actual)>=3,'Suffocation did not produce repeated realHP loss against armor'
            else:
                if rune==2:
                    r['corrosion_marks']=[a for a in auras(c.received[at:],target) if a['aura']==15425 and a['caster']==c.role]
                    assert r['corrosion_marks'],'Actual ownNPCcorrosion marker absent'
                sample=[]
                for n in range(5):
                    shot=len(c.received);cast(c,1530,target,30+rune*10+n);c.drain(1.6)
                    sample += [h for h in hits(c.received[shot:]) if h['spell']==1530 and h['caster']==c.role and h['target']==target]
                r['samples'].append({'rune':rune,'hits':sample})
                assert len(sample)>=3,'Not enough actual normal-hit settlements'
            if target not in c.dead:gm(c,f'kill {target}')
            fixtures.discard(target)
            if mode!='suffocation' and rune==0:c.drain(30)
        if mode!='suffocation':
            baseline=[-h['delta'] for h in r['samples'][0]['hits']]
            corrosion=[-h['delta'] for h in r['samples'][1]['hits'] if h['delta']<0]
            r['damage_comparison']={'ordinary_cloud':baseline,'corrosive_cloud':corrosion}
            assert corrosion and min(corrosion)>max(baseline),'Corrosion did not bypass the actual20defense with same ordinary-cloud bonuses'
        r['errors']=c.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=c.errors if c else [])
    finally:
        if c:
            for target in fixtures:
                if target not in c.dead:
                    try:gm(c,f'kill {target}')
                    except Exception:pass
            c.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

"""Realm real attributes/expiry, Roar damage/decay and both awakened entries."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory,spawn_owned_npc
from probe_archer_mines import jump
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import attributes,removed,point_cast
from catalog import rows
def main():
    out=Path(sys.argv[1]);mode=sys.argv[2];rune=int(sys.argv[3]) if len(sys.argv)>3 else 0;c=v=None;fixtures=set()
    r={'success':False,'mode':mode,'rune':rune,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(5);r['role']=c.role;gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp')
        w=next(i for i in inventory(c.received) if i['template']==99900100)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        if mode in ('realm','realm-roaming'):
            if rune:gm(c,f'equiprune 1207 {rune}')
            if mode=='realm':
                gm(c,'god');gm(c,'jump sncs1');c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5)
            cast(c,1606 if mode=='realm-roaming' else 1206,c.role);c.drain(1.5)
            assert not {o for o in c.actors if o>>28==0}-{c.role},'Foreign role in buff test'
            base=attributes(c.received)
            if mode=='realm':
                target=spawn_owned_npc(c,2191);fixtures.add(target);mark=len(c.received)
                for serial in (10,11,12):cast(c,1200,target,serial);c.drain(1.4)
                r['baseline_hits']=[h for h in hits(c.received[mark:]) if h['caster']==c.role and h['spell']==1200 and h['target']==target]
                assert len(r['baseline_hits'])==3 and all(-h['delta']<=1 for h in r['baseline_hits']),'Holy fixture ordinary base damage exceeds defense bound'
            at=len(c.received);cast(c,1207,c.role,2);c.drain(1.5)
            aid=12071 if mode=='realm-roaming' else 12070;attribute=3 if aid==12071 else 32
            state=next(a for a in auras(c.received[at:],c.role) if a['aura']==aid);r['state']=state
            if mode=='realm':
                mark=len(c.received)
                for serial in range(20,26):cast(c,1200,target,serial);c.drain(1.4)
                r['holy_hits']=[h for h in hits(c.received[mark:]) if h['caster']==c.role and h['spell']==1200 and h['target']==target]
                assert len(r['holy_hits'])==6 and any(-h['delta']>1 for h in r['holy_hits']),'Realm Holy did not increase real damage to ordinary monster'
                assert all(-h['delta']<=1+(12 if rune==1 else 10) for h in r['holy_hits']),'Holy exceeded authored random upper bound'
                c.drain(11);assert removed(c.received[at:],c.role,state['instance'])
                mark=len(c.received);cast(c,1200,target,31);c.drain(1.4)
                assert all(-h['delta']<=1 for h in hits(c.received[mark:]) if h['caster']==c.role and h['spell']==1200 and h['target']==target),'Expired Holy still affected attack'
            else:
                r['increment']=attributes(c.received).get(attribute,0)-base.get(attribute,0)
                assert r['increment']==10,'Realm actual defense amount wrong'
                c.drain(18);assert removed(c.received[at:],c.role,state['instance'])
                assert attributes(c.received).get(attribute,0)==base.get(attribute,0),'Realm buff did not roll back'
        elif mode.startswith('roar'):
            v=Tracked(0);r['victim']=v.role;gm(v,'level 59');gm(v,'fullhp');gm(v,'pk 3');gm(c,'pk 3')
            gm(c,f'equiprune 1218 {rune}')
            rank=next(p[5] for k,p in reversed(c.received) if k==101 and struct.unpack_from('<H',p,2)[0]==1218);r['rank']=rank
            record=next(row for row in rows('spell_var.txt') if row.get('ID')=='1218' and row.get('RuneSlotID')==str(rune) and row.get('Level')==str(rank))
            params={record['Variable'+str(i)]:int(record['Value'+str(i)]) for i in range(1,13) if record.get('Variable'+str(i))}
            jump(c,29328,16688);jump(v,29328,16464 if mode=='roar-far' else 16656);c.drain(9);v.drain(.1)
            assert not {o for a in (c,v) for o in a.actors if o>>28==0}-{c.role,v.role},'Foreign role'
            base=attributes(c.received);at=len(c.received);cast(c,1218,v.role);c.drain(1.6);v.drain(.1)
            r['hits']=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['spell']==1218 and h['target']==v.role and h['delta']<0]
            flat=params['X4' if mode=='roar-far' else 'X1'];coef=params['X1' if rune==3 else 'X2'];attacker=attributes(c.received);defender=attributes(v.received)
            lower=max(0,flat+attacker[6]*coef//10000-defender[3]);r['expected_minimum']=lower
            assert len(r['hits'])==1 and -r['hits'][0]['delta']>=lower>0,'Roar missing native flat damage or true target'
            assert any(a['aura']==12180 for a in auras(c.received[at:],v.role)),'Roar target guard marker missing'
            if rune==2:
                state=next(a for a in auras(c.received[at:],c.role) if a['aura']==12181)
                top=attributes(c.received).get(3,0)-base.get(3,0);r['full_bonus']=top;r['states']=auras(c.received[at:],c.role)
                count=params['X3'];expected=(params['X6']//count)*count
                assert top==expected,'Roar self full stack bonus wrong'
                c.drain(2.4);middle=attributes(c.received).get(3,0)-base.get(3,0);r['decay']=[top,middle]
                assert 0<middle<top,'Roar bonus did not decay after3seconds'
                c.drain(4);assert removed(c.received[at:],c.role,state['instance'])
                assert all(attributes(c.received).get(a,0)==base.get(a,0) for a in (3,32)),'Roar bonus did not fully roll back'
        else:
            skill=int(mode);gm(c,f'learnspell {skill} 0');gm(c,'god');gm(c,'jump sncs1');c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5)
            assert not {o for o in c.actors if o>>28==0}-{c.role},'Foreign role'
            for _ in range(2):fixtures.add(spawn_owned_npc(c,5263))
            at=len(c.received);point_cast(c,skill,*c.position);c.drain(3)
            r['hits']=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['spell']==skill and h['target'] in fixtures and h['delta']<0]
            assert {h['target'] for h in r['hits']}==fixtures,'Awakened skill failed real area damage'
            c.game.send(struct.pack('<HI',1007,0x5771));assert c.wait(1010),'Awakened attack disconnected player'
        r['errors']=c.errors+(v.errors if v else []);assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=(c.errors if c else [])+(v.errors if v else []))
    finally:
        if c:
            for obj in fixtures:
                if obj not in c.dead:
                    try:gm(c,f'kill {obj}')
                    except Exception:pass
        for a in (v,c):
            if a:a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

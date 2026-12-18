"""Observe native passive equip, idle soul timer and probabilistic extra arrows."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_reactive import auras,hits,cast

def main():
    out=Path(sys.argv[1]);rune=int(sys.argv[2]) if len(sys.argv)>2 else 0
    r={'success':False,'focus_rune':rune,'gui_verified':False,'owned_roles_only':True};c=None;targets=set()
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(3);r['role']=c.role;gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp')
        weapon=next(i for i in inventory(c.received) if i['template']==99900070)
        c.game.send(struct.pack('<HBBBB',44,weapon['container'],weapon['slot'],0,0));assert c.wait(129)
        if rune:gm(c,f'equiprune 2051 {rune}')
        baseline_attack=next(struct.unpack_from('<i',p,3)[0] for k,p in reversed(c.received) if k==77 and p[2]==7)
        r['accuracy']=[struct.unpack_from('<i',p,3)[0] for k,p in c.received if k==77 and p[2]==20]
        assert r['accuracy'] and r['accuracy'][-1]>=14,('Precision missing',r['accuracy'])
        # Learning automatically equips Focus; regeneration runs its normal native aura timer.
        c.drain(13)
        r['idle_souls']=auras(c.received,c.role)
        phases=set(range(20514,20518)) if rune==1 else set(range(20510,20513 if rune==3 else 20514))
        assert phases<={s['aura'] for s in r['idle_souls']},'Idle regen did not advance every required phase'
        if rune==3:assert not any(s['aura']==20513 for s in r['idle_souls']),'Three-soul rune grew a fourth phase'
        transition=len(c.received);gm(c,'jump sncs1');assert any(k==41 for k,p in c.received[transition:]) or c.wait(41)
        c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.3)
        mark=len(c.received);attempts=0
        for serial in range(1,61):
            assert not [oid for oid in c.actors if oid>>28==0 and oid!=c.role],'Foreign player'
            old=set(c.npcs);gm(c,'summonnpc 5218');c.drain(.15)
            fresh=[o for o,n in c.npcs.items() if o not in old and n.get('template')==5218];assert len(fresh)==1
            target=fresh[0];targets.add(target);cast(c,2041,target,serial);c.drain(1.1);attempts+=1
            if target not in c.dead:gm(c,f'kill {target}')
            targets.discard(target)
            observed=hits(c.received[mark:])
            if any(h['spell']==20430 for h in observed) and any(h['spell']==20511+rune for h in observed):break
        r['attempts']=attempts;r['hits']=hits(c.received[mark:]);r['combat_souls']=auras(c.received[mark:],c.role)
        for sid in (20430,20511+rune):assert any(h['spell']==sid for h in r['hits']),('Missing real child arrow',sid)
        full={a['instance'] for a in auras(c.received,c.role) if a['aura']==max(phases)}
        removed={struct.unpack_from('<I',p,6)[0] for k,p in c.received[mark:] if k==117 and struct.unpack_from('<I',p,2)[0]==c.role}
        r['consumed_full_souls']=sorted(full&removed)
        assert len(full&removed)>=sum(h['spell']==20511+rune for h in r['hits']),'Focus bonus repeated without consuming full souls'
        if rune==1:
            c.drain(11)
            values=[struct.unpack_from('<i',p,3)[0] for k,p in c.received[mark:] if k==77 and p[2]==7];r['hunter_attack_changes']=values
            assert values and max(values)>baseline_attack and values[-1]==baseline_attack,'Hunter upper attack did not apply/rollback'
        r['errors']=c.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:
        r.update(error=str(exc),traceback=traceback.format_exc())
        if c:r['recent']=[{'id':k,'hex':p.hex()} for k,p in c.received[-100:] if k in (77,97,116,117,118)]
    finally:
        if c:
            for target in targets:
                try:gm(c,f'kill {target}')
                except Exception:pass
            c.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

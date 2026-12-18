"""Blood conversion is triggered by real damage /60 damaging NPC attacks."""
from pathlib import Path
import json,secrets,struct,sys,time,traceback
from probe_skills import Tracked,gm,inventory,spawn_owned_npc
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import attributes,removed
from probe_rogue_sacrifice import hp
def main():
    out=Path(sys.argv[1]);mode=sys.argv[2];rune=int(sys.argv[3]) if len(sys.argv)>3 else 0;c=None;fixtures=set()
    r={'success':False,'mode':mode,'rune':rune,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(5);r['role']=c.role;gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp')
        w=next(i for i in inventory(c.received) if i['template']==99900100)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        if rune:gm(c,f'equiprune 1211 {rune}')
        gm(c,'jump sncs1');c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5)
        assert not {o for o in c.actors if o>>28==0}-{c.role},'Foreign role'
        base=attributes(c.received);at=len(c.received);cast(c,1606 if mode=='incoming' else 1206,c.role);c.drain(1.5)
        counters={a['aura'] for a in auras(c.received[at:],c.role)}
        assert (12112 if mode=='incoming' else 12110) in counters,'Blood counter absent'
        if rune==3:assert {12110,12112}<=counters,'Dual-mode passive failed to enable both counters'
        if mode=='incoming':
            for _ in range(6):fixtures.add(spawn_owned_npc(c,951))
            deadline=time.monotonic()+100
            while time.monotonic()<deadline and not any(a['aura']==12114 for a in auras(c.received[at:],c.role)):
                c.drain(.5);assert hp(c)[0]>100,'Owned damage fixture exceeded safe HP budget'
            state=next(a for a in auras(c.received[at:],c.role) if a['aura']==12114)
            r['incoming_hits']=[h for h in hits(c.received[at:]) if h['caster'] in fixtures and h['target']==c.role and h['delta']<0]
            assert 60<=len(r['incoming_hits'])<=70,'Blood proc did not match native60 damaging attacks'
            assert attributes(c.received)[34]==base.get(34,0)+300,'Blood defense stack not actual3percent'
            for obj in fixtures:gm(c,f'kill {obj}')
            c.drain(9);assert removed(c.received[at:],c.role,state['instance'])
            assert attributes(c.received)[34]==base.get(34,0),'Blood defense did not roll back'
        else:
            target=spawn_owned_npc(c,951);fixtures.add(target)
            for serial in range(1,25):
                cast(c,1200,target,serial);c.drain(1.4)
                if any(a['aura']==12111 for a in auras(c.received[at:],c.role)):break
            r['hits']=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['target']==target and h['delta']<0]
            r['states']=auras(c.received[at:],c.role)
            state=next(a for a in r['states'] if a['aura']==12111);r['state']=state
            dots=[-struct.unpack_from('<i',p,16)[0] for k,p in c.received[at:] if k==119 and struct.unpack_from('<I',p,8)[0]==c.role and struct.unpack_from('<I',p,12)[0]==target]
            r['actual_damage']=sum(-h['delta'] for h in r['hits'])+sum(dots)
            threshold=50 if rune==2 else 100
            assert threshold<=r['actual_damage']<threshold+50,'Blood did not follow actual cumulative damage threshold'
            assert attributes(c.received)[35]>=base.get(35,0)+300,'Blood actual damage enhancement absent'
            assert (15000<=state['duration']<=15063) if rune==1 else (8000<=state['duration']<=8063),'Blood native duration missing'
            gm(c,f'kill {target}');c.drain(17 if rune==1 else 10)
            assert removed(c.received[at:],c.role,state['instance']) and attributes(c.received)[35]==base.get(35,0),'Blood offensive effect did not expire/roll back'
        r['errors']=c.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=c.errors if c else [])
    finally:
        if c:
            for obj in fixtures:
                if obj not in c.dead:
                    try:gm(c,f'kill {obj}')
                    except Exception:pass
            c.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

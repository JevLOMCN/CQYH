"""Owned live spear accuracy, fighting-spirit mode and tearing assertions."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory,spawn_owned_npc
from probe_archer_reactive import cast,auras,hits
from probe_rogue_core import attributes,removed,point_cast
from probe_archer_mines import jump

def main():
    out=Path(sys.argv[1]);mode=sys.argv[2];rune=int(sys.argv[3]) if len(sys.argv)>3 else 0
    c=v=None;fixtures=set();r={'success':False,'mode':mode,'rune':rune,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(5);r['role']=c.role;gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp')
        w=next(i for i in inventory(c.received) if i['template']==99900100)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129);c.drain(.5)
        base=attributes(c.received);r['base']=base
        assert base[20]>=15,'Learned intermediate spear accuracy not equipped'
        if mode=='modes':
            if rune:gm(c,f'equiprune 1206 {rune}')
            base=attributes(c.received);at=len(c.received);cast(c,1206,c.role);c.drain(1.5)
            r['fury']=attributes(c.received);r['fury_states']=auras(c.received[at:],c.role)
            assert any(a['aura']==12060 for a in r['fury_states'])
            assert r['fury'][7]-base[7]==(8 if rune==2 else 4),'Fury attack increment wrong'
            assert r['fury'][2]-base[2]==(4 if rune==1 else 0),'Fury scale defense wrong'
            c.drain(30);at=len(c.received);cast(c,1606,c.role,2);c.drain(1.5)
            r['roaming']=attributes(c.received);r['roaming_states']=auras(c.received[at:],c.role)
            assert any(a['aura']==12061 for a in r['roaming_states']),'Learned child mode missing'
            assert r['roaming'][7]==base[7],'Fury attack did not roll back'
            assert r['roaming'][2]-base[2]==(8 if rune==2 else 8 if rune==1 else 4),'Roaming defense wrong'
            first=next(a for a in r['fury_states'] if a['aura']==12060)
            assert removed(c.received[at:],c.role,first['instance']),'Mutually exclusive Fury remained'
        elif mode in ('push','thrust','thrust-hit'):
            v=Tracked(0);r['victim']=v.role
            for a,level in ((c,60),(v,59)):
                gm(a,f'level {level}');gm(a,'fullhp');gm(a,'fullmp');gm(a,'pk 3')
            jump(c,29328,16688);jump(v,29392 if mode=='thrust' else 29328,16656);c.drain(9);v.drain(.1)
            if mode=='thrust' and rune==3:
                # Training scene separates displacement from public-map NPC
                # traffic. Do not GM-remove unrelated actors to clear a lane.
                for a in (c,v):
                    gm(a,'jump sncs1');a.game.send(struct.pack('<HH',642,0));assert a.wait(39);a.drain(.5)
                origin=c.position
                jump(v,origin[0]+256,origin[1]+256)
                # Prove all six cells accept authoritative occupancy first.
                # A busy/blocked corridor is not a six-grid movement fixture.
                route=None
                for x,y in ((origin[0]+dx,origin[1]+dy) for dx,dy in ((0,0),(128,0),(-128,0),(0,192))):
                    valid=True
                    for step in range(7):
                        jump(c,x,y-step*32)
                        if c.position!=(x,y-step*32):valid=False;break
                        if any(o!=c.role and max(abs(pos[0]-x),abs(pos[1]-(y-step*32)))<64 for o,pos in c.actors.items()):valid=False;break
                    if valid:route=(x,y);break
                assert route,'No legal six-grid corridor available'
                jump(c,*route);jump(v,route[0]+64,route[1]-32);c.drain(.5);v.drain(.1)
                r['validated_corridor']=route
            assert not {o for a in (c,v) for o in a.actors if o>>28==0}-{c.role,v.role},'Foreign role'
            skill=1202 if mode=='push' else 1204
            if rune:gm(c,f'equiprune {skill} {rune}')
            at=len(c.received);start=c.position;target_start=v.position
            if mode=='thrust':point_cast(c,skill,start[0],start[1]-256)
            else:cast(c,skill,v.role)
            c.drain(3);v.drain(.1)
            r.update(start=start,end=c.position,target_start=target_start,target_end=v.position,hits=hits(c.received[at:]),packets={k:sum(t==k for t,p in c.received[at:]) for k in (44,48,49,97)})
            if mode=='push':
                assert v.position!=target_start,'Lower-level enemy was not pushed'
                assert not any(h['caster']==c.role and h['target']==v.role and h['delta']<0 for h in r['hits']),'Utility push inflicted damage'
            elif mode=='thrust':
                distance=max(abs(c.position[i]-start[i]) for i in (0,1));r['distance']=distance
                assert distance==32*(6 if rune==3 else 4),'Thrust displacement wrong'
            else:
                assert c.position==start,'Thrust crossed occupied neighboring cell'
                assert any(h['caster']==c.role and h['target']==v.role and h['spell']==1204 and h['delta']<0 for h in r['hits']),'Thrust failed to hit enemy on blocked path'
        elif mode=='tear':
            gm(c,'equiprune 1205 1');gm(c,'god');gm(c,'jump sncs1');c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5)
            assert not {o for o in c.actors if o>>28==0}-{c.role},'Foreign role'
            target=spawn_owned_npc(c,951);fixtures.add(target);at=len(c.received)
            for serial in range(1,15):
                cast(c,1200,target,serial);c.drain(1.4)
                if any(k==119 and struct.unpack_from('<H',p,6)[0]==12050 and struct.unpack_from('<i',p,16)[0]==-10 for k,p in c.received[at:]):break
            r['states']=auras(c.received[at:],target);r['hits']=hits(c.received[at:])
            assert any(a['aura']==12050 for a in r['states']),'Guaranteed Hook rune did not append tearing'
            ticks=[struct.unpack_from('<i',p,16)[0] for k,p in c.received[at:] if k==119 and struct.unpack_from('<H',p,6)[0]==12050 and struct.unpack_from('<I',p,12)[0]==target]
            r['ticks']=ticks;assert ticks and min(ticks)==-10,'Tearing never reached actual five-stack damage'
            c.drain(7)
            state=r['states'][-1];assert removed(c.received[at:],target,state['instance']),'Tearing did not naturally expire'
        else:raise ValueError(mode)
        r['errors']=c.errors+(v.errors if v else []);assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=c.errors if c else [])
    finally:
        if c:
            for obj in fixtures:
                if obj not in c.dead:
                    try:gm(c,f'kill {obj}')
                    except Exception:pass
            if v:v.close()
            c.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

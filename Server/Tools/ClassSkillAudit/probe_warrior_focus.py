"""Basic Sword hunter rune: actual wild-NPC rolls and player exclusion."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory,spawn_owned_npc,wait_for_private_players
from probe_archer_reactive import cast
from probe_archer_mines import jump
from probe_rogue_core import attributes
from probe_rogue_sacrifice import hp
def rolls(events,caster,target):
    return [{'spell':struct.unpack_from('<H',p,6)[0],'flags':struct.unpack_from('<H',p,25)[0],'delta':struct.unpack_from('<i',p,17)[0]} for k,p in events if k==97 and struct.unpack_from('<I',p,2)[0]==caster and struct.unpack_from('<I',p,13)[0]==target]
def main():
    out=Path(sys.argv[1]);c=v=None;actors=[];fixtures=set();r={'success':False,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(0);actors.append(c);gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp');gm(c,'pk 3');gm(c,'additem 99900002 1')
        w=next(i for i in inventory(c.received) if i['template']==99900002 and i['container']!=0)
        c.game.send(struct.pack('<HBBBB',44,w['container'],w['slot'],0,0));assert c.wait(129)
        gm(c,'god');gm(c,'jump sncs1');c.game.send(struct.pack('<HH',642,0));assert c.wait(39);c.drain(.5);wait_for_private_players(actors)
        r['npc_rolls']={}
        if '--reuse-base' in sys.argv:
            previous=Path(sys.argv[sys.argv.index('--reuse-base')+1]);baseline=json.loads(previous.read_text(encoding='utf8'))['npc_rolls']['0']
            assert len(baseline)==30 and any(s['flags']&4 for s in baseline),'No complete real baseline to reuse'
            r['npc_rolls']['0']=baseline;r['reused_baseline']=str(previous)
        for rune in (0,4):
            if str(rune) in r['npc_rolls']:continue
            gm(c,f'equiprune 1031 {rune}');samples=[]
            for serial in range(1,31):
                # This is an accuracy test, not survival or healing acceptance.
                # Restore only the owned fixture between independent NPC rolls.
                gm(c,'fullhp')
                target=spawn_owned_npc(c,951);fixtures.add(target)
                tx,ty=c.actors[target]
                for dx,dy in ((0,1),(1,0),(0,-1),(-1,0),(1,1),(-1,-1),(1,-1),(-1,1)):
                    desired=(tx+dx*32,ty+dy*32);jump(c,*desired)
                    if c.position==desired:break
                assert c.position==desired,'No legal adjacent melee fixture position'
                c.drain(.3)
                at=len(c.received);cast(c,1030,target,serial);c.drain(1.4);actual=rolls(c.received[at:],c.role,target)
                r['last_npc_attempt']={'rune':rune,'serial':serial,'caster':c.position,'target':c.actors.get(target),'rolls':actual,'combat':[{'id':k,'hex':p.hex()} for k,p in c.received[at:] if k in (94,95,96,97,108,99)]}
                assert len(actual)==1,'Missing actual NPC attack roll';samples.extend(actual)
                if target not in c.dead:gm(c,f'kill {target}')
                fixtures.discard(target)
            r['npc_rolls'][str(rune)]=samples
        assert any(s['flags']&4 for s in r['npc_rolls']['0']),'Ordinary-NPC comparison contained no natural dodge'
        assert not any(s['flags']&4 for s in r['npc_rolls']['4']),'Hunter rune failed ordinary-NPC hit guarantee'
        v=Tracked(2);actors.append(v);gm(v,'level 60');gm(v,'fullhp');gm(v,'pk 3')
        for slot in (11,12):
            gm(v,'additem 99940014 1');item=next(i for i in inventory(v.received) if i['template']==99940014 and i['container']!=0)
            v.game.send(struct.pack('<HBBBB',44,item['container'],item['slot'],0,slot));assert v.wait(129)
        jump(c,29328,16688,scene=142);c.game.send(struct.pack('<HH',642,0));assert c.wait(39)
        jump(v,29328,16656,scene=142);c.drain(9);v.drain(.1);wait_for_private_players(actors)
        assert v.role in c.actors and c.scene==v.scene==142
        r.update(accuracy=attributes(c.received)[20],player_agility=attributes(v.received)[21]);assert r['player_agility']>r['accuracy']
        r['player_rolls']=[]
        for serial in range(60,120):
            at=len(c.received);cast(c,1030,v.role,serial);c.drain(1.4);v.drain(.05)
            actual=rolls(c.received[at:],c.role,v.role);assert len(actual)==1,'Missing actual player attack roll';r['player_rolls'].extend(actual)
            if any(s['flags']&4 for s in actual):break
            assert hp(v)[0]>100,'Player accuracy fixture exhausted its real HP budget'
        assert any(s['flags']&4 for s in r['player_rolls']),'NPC-only hit guarantee incorrectly affected players'
        r['errors']=[e for a in actors for e in a.errors];assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=[e for a in actors for e in a.errors])
    finally:
        if c:
            for obj in fixtures:
                if obj not in c.dead:
                    try:gm(c,f'kill {obj}')
                    except Exception:pass
        for a in reversed(actors):a.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())

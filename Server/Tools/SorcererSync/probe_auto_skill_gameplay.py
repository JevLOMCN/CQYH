"""Real WS settings upload; no cast requests during auto-cast assertions."""
from pathlib import Path
import json,secrets,struct,sys,time
sys.path.insert(0,r'D:\1.05\server-runtime-ws')
from probe_ws_functional_chain import Client
from probe_ws_basics import gm

def settings(c,mask):
    c.game.send(struct.pack('<HHBI',137,9,103,mask))

def casts(c,events,spell):
    return [p.hex() for k,p in events if
        (k==94 and struct.unpack_from('<I',p,2)[0]==c.role and struct.unpack_from('<H',p,6)[0]==spell)
        or (k in (95,96) and struct.unpack_from('<I',p,4)[0]==c.role and struct.unpack_from('<H',p,8)[0]==spell)]

def devour_active(c):
    active={}
    for k,p in c.received:
        if k==120:
            active={struct.unpack_from('<I',p,a+2)[0]:struct.unpack_from('<H',p,a)[0] for a in range(4,len(p),15)}
        elif k==116 and struct.unpack_from('<I',p,2)[0]==c.role:
            active[struct.unpack_from('<I',p,8)[0]]=struct.unpack_from('<H',p,6)[0]
        elif k==117 and struct.unpack_from('<I',p,2)[0]==c.role:
            active.pop(struct.unpack_from('<I',p,6)[0],None)
    return any(32150<=id<=32153 for id in active.values())

def main():
    output=Path(sys.argv[1]); result={'success':False,'gui_observed':False,'no_auto_battle_switch':True}
    original=secrets.token_hex
    secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    c=None;fixture_cd_disabled=False
    try:
        c=Client('au',class_id=6);result['role']=c.role
        for cmd in ('level 60','fullhp','fullmp'):gm(c,cmd)
        c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,20);assert c.wait(1004);c.enter()
        mark=len(c.received);gm(c,'jump sncs1')
        assert any(k==41 for k,p in c.received[mark:]) or c.wait(41)
        c.game.send(struct.pack('<HH',642,0));assert c.wait(39);assert c.scene==174
        for cmd in ('forgetspell 3204','forgetspell 3213','learnspell 3213 0','fullmp'):gm(c,cmd)
        result['initial_aura_packets']=[p.hex() for k,p in c.received if k in (113,120)]
        mark=len(c.received);settings(c,0);c.drain(1.5)
        assert not casts(c,c.received[mark:],3213),'Unchecked self skill cast'
        mark=len(c.received);settings(c,1<<3);c.drain(3)
        result['idle_self_casts']=casts(c,c.received[mark:],3213)
        assert result['idle_self_casts'],'Checked self skill did not cast while idle'
        settings(c,0);c.drain(.5)
        before=set(c.npcs);gm(c,'summonnpc 2485');c.drain(1)
        fresh=[oid for oid,n in c.npcs.items() if oid not in before and n.get('template')==2485]
        assert len(fresh)==1,'No isolated owned NPC fixture'
        target=fresh[0];result['target']=target
        c.game.send(struct.pack('<HI',31,target));c.drain(.3)
        mark=len(c.received);settings(c,1<<8);c.drain(4)
        result['targeted_auto_casts']=casts(c,c.received[mark:],3202)
        assert result['targeted_auto_casts'],'Checked targeted skill did not cast after target selection'
        result['damage']=[p.hex() for k,p in c.received[mark:] if k==97 and struct.unpack_from('<I',p,2)[0]==c.role
            and struct.unpack_from('<H',p,6)[0]==3202 and struct.unpack_from('<I',p,13)[0]==target
            and struct.unpack_from('<i',p,17)[0]<0]
        assert result['damage'],'No real auto skill damage'
        settings(c,0);c.drain(1)
        mark=len(c.received);c.drain(11)
        assert not casts(c,c.received[mark:],3202),'Uncheck failed to stop auto skill'
        # Devour's authored automatic range is ONE grid, unlike the previous
        # seven-grid attack. GM spawns this dummy two grids away.
        point=c.npcs[target];x=point['x']*4;y=point['y']*4
        ox=round((x-131072+y)*100000/(2*70710));oy=round((y-x+131072)*100000/(2*70710))
        mark=len(c.received);gm(c,f'jump {ox} {oy}')
        if any(k==41 for k,p in c.received[mark:]):
            c.game.send(struct.pack('<HH',642,0));assert c.wait(39)
        c.drain(.5)
        result['devour_position']={'owner':c.position,'target':[point['x'],point['y']]}
        assert max(abs(point['x']-c.position[0]),abs(point['y']-c.position[1]))<=32,'Devour fixture is outside one native grid'
        c.game.send(struct.pack('<HI',31,target));c.drain(.2)
        gm(c,'fullmp')
        full_mp=next(struct.unpack_from('<i',p,2)[0] for k,p in reversed(c.received) if k==79)
        # Fixture only: temporarily disable this disposable role's cooldown so
        # normal toggles can consume MP. Restore it BEFORE either auto assertion.
        gm(c,'cd');fixture_cd_disabled=True  # No argument is Lua nil; text 'false' is truthy.
        low_mp=full_mp
        for cycle in range(4):
            if devour_active(c):c.game.send(struct.pack('<HH',33,3215));c.drain(.2)
            if low_mp<full_mp//10:break
            c.game.send(struct.pack('<HH',33,3215))
            for step in range(18):
                c.drain(.5)
                low_mp=next(struct.unpack_from('<i',p,2)[0] for k,p in reversed(c.received) if k==79)
                if low_mp<full_mp//10:break
            if low_mp<full_mp//10:break
        if devour_active(c):c.game.send(struct.pack('<HH',33,3215));c.drain(.2)
        assert not devour_active(c),'Devour fixture aura was not removed normally'
        gm(c,'cd 1');fixture_cd_disabled=False
        result['devour_fixture_cooldown_override_only']=True
        result['devour_assertions_normal_cooldown']=True
        result['devour_low_mp']=low_mp
        assert low_mp<full_mp//10,'Native fixture did not reach insufficient MP'
        mark=len(c.received);settings(c,1<<5);c.drain(4)
        assert not casts(c,c.received[mark:],3215),'Devour restarted without enough MP for its native tick'
        mark=len(c.received);gm(c,'fullmp');c.drain(2)
        result['devour_auto_casts']=casts(c,c.received[mark:],3215)
        assert result['devour_auto_casts'],'Devour did not start automatically when MP became sufficient'
        settings(c,0)
        result['errors']=c.errors;assert not c.errors
        result['success']=True
    except BaseException as error:
        result['error']=str(error);raise
    finally:
        if c and fixture_cd_disabled:
            try:gm(c,'cd 1')
            except Exception:pass
        if c:c.close()
        secrets.token_hex=original
        output.write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8')
        print(json.dumps(result,ensure_ascii=False))
if __name__=='__main__':main()

"""v63 local owned-role end-to-end verification. Never reuse an existing role.

Do not run before root supplies final GS SHA and READY. Ordinary actions pass
through the current production Runtime codec and real local Gate/GS; GM only
prepares this probe's newly registered role level/items/wallet.
"""
import argparse
import hashlib
import importlib.util
import json
import math
from pathlib import Path
import struct
import subprocess
import sys
import time

HERE=Path(__file__).resolve().parent
if len(sys.argv)==1:sys.argv.append('--help')
spec=importlib.util.spec_from_file_location('mount_fixtures',HERE.parent/'guild-social/probe.py')
f=importlib.util.module_from_spec(spec);spec.loader.exec_module(f)
RUNTIME=Path('D:/1.05/releases/ws-release-20261201-v2/runtime')
CODEC=HERE/'codec/bin/Release/net8.0-windows/Codec.dll'
P=lambda fmt,*v:struct.pack('<'+fmt,*v)
U32=lambda b,at:struct.unpack_from('<I',b,at)[0]

def codec(mode,data,*args):
    result=subprocess.run(['dotnet',str(CODEC),mode,data.hex(),*map(str,args)],capture_output=True,text=True,encoding='utf-8',check=True)
    return json.loads(result.stdout)

def up(data):
    result=codec('up',data);assert result.get('accepted'),result
    return bytes.fromhex(result['hex'])

class Owned(f.Probe):
    serial=0
    def enter(self):
        assert self.game.sizes[909]==2,'Not the coordinated v63 Gate mount profile'
        self.game.send(P('H',909))
        super().enter()

def batch(client,packet,seconds=.7):
    at=len(client.received);error=len(client.errors)
    client.game.send(packet);client.drain(seconds)
    return client.received[at:],client.errors[error:]

def current_mounts(client):
    raw=next((p for k,p in reversed(client.received) if k==28),None)
    assert raw and len(raw)>=16 and len(raw)%2==0,(raw,client.errors[-4:])
    assert struct.unpack_from('<H',raw,2)[0]==len(raw)
    souls=list(struct.unpack_from('<6H',raw,4));owned=list(struct.unpack('<'+'H'*((len(raw)-16)//2),raw[16:]))
    native=codec('down',raw);assert native.get('accepted'),native
    projected=bytes.fromhex(native['hex'])
    assert struct.unpack_from('<H',projected)[0]==29 and projected[4:16]==raw[4:16]
    expected=[57 if x==55 else x for x in owned]
    assert list(struct.unpack('<'+'H'*len(expected),projected[16:]))==expected
    return {'souls':souls,'owned':owned,'new_owned':expected,'legacy_hex':raw.hex(),'current_hex':projected.hex()}

def messages(events):
    return [p[20:].split(b'\0',1)[0].decode('utf-8','replace') for k,p in events if k==541 and len(p)>=23]

def inventory(client):return f.inventory(client.received)
def item(client,template):return next((r for r in inventory(client) if r['template']==template),None)
def balances(client):return f.balances(client)

def use(client,template):
    row=item(client,template);assert row,('Missing fixture item',template)
    return batch(client,up(P('HBB',45,row['container'],row['slot'])),.9)

def give(client,template):f.gm(client,f'additem {template} 1');assert item(client,template)
def select(client,mount):return batch(client,up(P('HB',220,mount)))
def soul(client,slot,mount):return batch(client,up(P('HBH',221,slot,mount)))

def cast(client,spell,seconds=1.2):
    client.serial=(client.serial+1)&255
    x,y=client.position
    request=P('HHBBIHHH',34,spell,client.serial,0,client.role,x,y,0)+b'\0'*4
    return batch(client,up(request),seconds)

def option(client,number):return batch(client,up(P('HI',120,number)),.65)

def menu(events):
    return next((p[8:].split(b'\0',1)[0].decode('utf-8','replace') for k,p in events if k==167),None)

def open_menu(client):
    events,errors=cast(client,45986)
    text=menu(events)
    assert text and all('<#SO:'+str(n)+'>' in text for n in range(901151,901157)),(messages(events),errors,[(k,len(p)) for k,p in events])
    return text

def riding(client,mount):
    events,errors=cast(client,4587,1.4)
    raw=next((p for k,p in events if k==145 and len(p)==7 and U32(p,2)==client.role and p[6]==mount),None)
    assert raw,('Normal Riding skill did not mount selected ID',mount,errors,[(k,p.hex()) for k,p in events if k in [95,96,145,146,317]])
    return {'server_mount':mount,'projected_ack':codec('down',raw)}

def finish_transfer(client,mark,target,xyz):
    request=next((p for k,p in client.received[mark:] if k==41),None)
    if request:
        assert U32(request,6)==target,(target,request.hex())
        client.game.send(P('HH',642,0));entered=client.wait(39,15,lambda p:U32(p,2)==target)
        assert entered,'No real arrival acknowledgement'
    client.drain(1.2)
    assert client.scene==target,(target,client.scene,client.errors[-4:])
    expected=(xyz[0]/4,xyz[1]/4)
    assert math.dist(client.position,expected)<=130,('Actual city anchor too far',client.position,expected)
    return {'scene':client.scene,'position':client.position,'anchor_cm':xyz,'scene_handshake':bool(request)}

def privilege(client):
    assert balances(client).get(4,0)==0
    f.gm(client,'addmoney 4 57600')
    def buy():
        events,_=batch(client,up(P('HBB',622,10,1)),1)
        packet=next((p for k,p in events if k==907 and len(p)==30 and struct.unpack_from('<H',p,4)[0]==752),None)
        assert packet,('Missing real authority752',[(k,len(p)) for k,p in events])
        role,now,kind,start,expire,previous=struct.unpack_from('<IIB3xIII',packet,6)
        assert role==client.role and kind==7 and start<=now<expire
        assert codec('expiry',packet,client.role,1).get('accepted')
        assert not codec('expiry',packet,client.role+1,1).get('accepted')
        assert not codec('expiry',packet,client.role,0).get('accepted')
        return {'role':role,'now':now,'type':kind,'start':start,'expire':expire,'previous_expire':previous,'legacy_hex':packet.hex()}
    first=buy();assert balances(client)[4]==28800 and first['expire']-first['start']==7*86400 and 0<=first['now']-first['start']<10
    second=buy();assert balances(client)[4]==0 and second['expire']-first['expire']==7*86400 and second['start']==first['start']
    client.save();mark=len(client.received);client.enter();client.in_world=True;client.drain(1)
    packet=next((p for k,p in client.received[mark:] if k==907 and len(p)==30 and struct.unpack_from('<H',p,4)[0]==752),None)
    assert packet and U32(packet,22)==second['expire'] and U32(packet,18)==first['start']
    assert balances(client)[4]==0
    return {'first':first,'renewal':second,'reenter_exact_expiry':U32(packet,22),'wallet':balances(client),'native_gui_verified':False}

def primary_checks(client,report):
    checks=report['checks'];initial=current_mounts(client)
    before=balances(client).copy()
    assert not codec('up',P('HB',220,55)).get('accepted'),'Retired current-client Ferrari55 should reject'
    assert not codec('up',P('HBH',221,6,51)).get('accepted'),'Seventh soul slot should reject at client boundary'
    events,_=select(client,57)
    assert 55 not in current_mounts(client)['owned'] and not any(k==317 and p[2]==55 for k,p in events)
    checks['unowned_alias_selection_rejected']={'state':current_mounts(client),'messages':messages(events)}
    f.gm(client,'level 30')
    give(client,19990004);events,_=use(client,19990004)
    expected=[39126,39130,39134,39135,39171,39136,39144,39145,39147,39148,39152]
    assert not item(client,19990004) and all(item(client,n) for n in expected)
    assert balances(client)==before
    checks['gift_real_inventory']={'gift':19990004,'received':expected,'wallet':balances(client)}
    use(client,39152);assert not item(client,39152) and 51 in current_mounts(client)['owned']
    events,_=soul(client,5,51);assert current_mounts(client)['souls'][5]==0
    assert any('尚未解锁' in x for x in messages(events)),messages(events)
    checks['locked_sixth_slot_rejected']={'messages':messages(events),'state':current_mounts(client)}
    give(client,19990004);rows_before=sorted(x['template'] for x in inventory(client));events,errors=use(client,19990004)
    assert item(client,19990004) and sorted(x['template'] for x in inventory(client))==rows_before and balances(client)==before
    checks['duplicate_gift_not_consumed']={'messages':messages(events),'errors':errors}
    give(client,39152);events,errors=use(client,39152)
    assert item(client,39152) and current_mounts(client)['owned'].count(51)==1
    checks['duplicate_activation_not_consumed']={'errors':errors,'messages':messages(events)}
    give(client,39000);use(client,39000)
    assert set(range(1,55))-{17}<=set(current_mounts(client)['owned'])
    events,_=soul(client,5,51);assert current_mounts(client)['souls'][5]==51
    checks['sixth_slot_real_equip']={'state':current_mounts(client),'messages':messages(events)}
    give(client,39156);use(client,39156);assert 55 in current_mounts(client)['owned'] and 57 in current_mounts(client)['new_owned']
    events,_=select(client,57);ack=next((p for k,p in events if k==317 and p[2]==55),None)
    assert ack and bytes.fromhex(codec('down',ack)['hex'])[2]==57
    client.save();client.enter();client.in_world=True;client.drain(1)
    assert current_mounts(client)['souls'][5]==51
    checks['alias55_current57_selection_save_reenter']={'state':current_mounts(client),'riding':riding(client,55)}
    cast(client,4587,1.2) # The normal Riding spell toggles this own mount off.
    soul(client,5,0);assert current_mounts(client)['souls'][5]==0
    checks['sixth_slot_real_clear']={'state':current_mounts(client)}
    select(client,51);riding(client,51)
    origin=client.scene;events,_=option(client,901151);assert client.scene==origin and any('失效' in x for x in messages(events))
    open_menu(client);origin=client.scene
    rejected,_=option(client,901155)
    assert client.scene==origin and any('等级' in x for x in messages(rejected)),messages(rejected)
    checks['pegasus_destination_level_rejected']={'fixture_level':30,'tracked_level':client.level,'scene':client.scene,'messages':messages(rejected),'wallet':balances(client)}
    option(client,901156);again=open_menu(client)
    assert client.scene==origin
    checks['pegasus_cancel_no_cooldown']={'reopened':True,'menu':again}
    option(client,901156)
    checks['privilege752'] = privilege(client)

def city_check(client,index,scene,xyz):
    f.gm(client,'level 60')
    if 51 not in current_mounts(client)['owned']:
        give(client,39152);use(client,39152)
    select(client,0);select(client,51)
    # Each city owns a fresh role, so no GM reset bypasses the two-hour cooldown.
    riding(client,51);text=open_menu(client)
    mark=len(client.received);client.game.send(up(P('HI',120,901151+index)));client.drain(.7)
    landing=finish_transfer(client,mark,scene,xyz)
    # Scene rules may dismount. A normal off/select/ride cycle makes the retry
    # prove cooldown rejection, rather than merely proving "not riding".
    select(client,0);select(client,51);riding(client,51)
    events,errors=cast(client,45986)
    assert not menu(events) and (any('1306' in error for error in errors) or any('冷却' in x for x in messages(events))),('Success did not start real cooldown',messages(events),errors)
    return {'menu':text,'landing':landing,'cooldown_reject_errors':errors,'cooldown_reject_messages':messages(events),'wallet':balances(client)}

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--expected-gs-sha',required=True);ap.add_argument('--ready-v63',action='store_true',required=True);args=ap.parse_args()
    gs=RUNTIME/'bin/gameserver/gameserver64.exe';actual=hashlib.sha256(gs.read_bytes()).hexdigest().upper()
    assert len(args.expected_gs_sha)==64 and actual==args.expected_gs_sha.upper(),'Final v63 GS SHA mismatch; no role created'
    report={'completed':False,'own_new_roles_only':True,'remote_used':False,'gui_verified':False,'gs_sha256':actual,'checks':{},'roles':[],'cleanup':[]}
    active=None
    try:
        for index,(scene,xyz) in enumerate([(143,(62700,47900,43776)),(147,(39100,55300,6144)),(102,(37019,46522,7026)),(231,(45798,40458,9322)),(50,(54578,27153,4163))]):
            active=Owned('mt');active.start();report['roles'].append(active.role)
            if index==0:primary_checks(active,report)
            report['checks']['city_'+str(scene)]=city_check(active,index,scene,xyz)
            report['cleanup'].append(active.close());active=None
            (HERE/'RESULT.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n','utf-8')
        report['completed']=True
    except Exception as ex:
        import traceback
        report['failure']=repr(ex);report['traceback']=traceback.format_exc()
    finally:
        if active:report['cleanup'].append(active.close())
        (HERE/'RESULT.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n','utf-8')
    print(json.dumps(report,ensure_ascii=True));return 0 if report['completed'] else 1

if __name__=='__main__':raise SystemExit(main())

"""Owned accounts only: WS70 transaction, WS255, inventory and persistence matrix."""
from pathlib import Path
import argparse,ast,json,secrets,struct,sys,time

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--output',type=Path,required=True);ap.add_argument('--classes',default='0,1,2,3,4,5,6');ap.add_argument('--no-pool',action='store_true');args=ap.parse_args()
    runtime=Path(r'D:\1.05\server-runtime-ws');audit=Path(r'D:\1.05\compat-audit-20261127')
    sys.path.insert(0,str(runtime));from probe_ws_functional_chain import Client
    from probe_ws_basics import gm,balances
    sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'WsSettingsSync'));import sync_basics as basic
    root=runtime/'bin/commonconfig';env={'struct':struct,'ROOT':root,'scenes':{r['ConfigName']:int(r['SceneID']) for r in basic.load((root/'setting/scene.txt').read_bytes())[2] if r.get('SceneID','').isdigit()}}
    for filename,names in [('probe_ws_sorcerer_stone.py',('u16','u32','records')),('probe_two_recovered_rewards.py',('command','npc_spawn','visit'))]:
        tree=ast.parse((audit/filename).read_text(encoding='utf-8'));nodes=[n for n in tree.body if isinstance(n,ast.FunctionDef) and n.name in names]
        assert len(nodes)==len(names);exec(compile(ast.Module(body=nodes,type_ignores=[]),filename,'exec'),env)
    class Tracked(Client):
        def __init__(self,job):self.items={};super().__init__('rf',class_id=job)
        def wait(self,wanted,seconds=8,predicate=lambda p:True):return super().wait(wanted,30 if wanted==1005 else seconds,predicate)
        def track(self,k,p):
            super().track(k,p)
            if k in (17,35,128):
                for item in env['records'](p,10 if k==17 else 41 if k==35 else 4):self.items[item['container'],item['slot']]=item
            elif k==130:self.items.pop((p[2],p[3]),None)
    ids={0:21001,1:21002,2:21004,3:21005,4:21003,5:21006,6:21007}
    starters={0:99900002,1:99900003,2:89900002,3:99900070,4:99900003,5:99900100,6:99900199}
    classes={0:'clsWarrior',1:'clsMage',2:'clsRogue',3:'clsArcher',4:'clsTaoist',5:'clsSpear',6:'clsSorcerer'}
    runes={int(r['RuneID']):r for r in basic.load((root/'setting/rune.txt').read_bytes())[2] if r.get('RuneID','').isdigit()}
    result={'success':False,'gui_verified':False,'owned_disposable_roles_only':True,'matrix':[]}
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        for job in map(int,args.classes.split(',')):
            c=None
            try:
                c=Tracked(job);gm(c,'level 1' if args.no_pool else 'level 60');gm(c,f'additem {starters[job]} 1');weapon=next(i for i in c.items.values() if i['template']==starters[job]);key=(weapon['container'],weapon['slot']);guid=weapon['guid_hex']
                env['visit'](c,6771,147);c.drain(.2)
                def reject(stone,label):
                    snapshot=repr(c.items)
                    money=balances(c).get(1,0);mark=len(c.received);err=len(c.errors)
                    c.game.send(struct.pack('<HBBi',70,*key,stone));c.drain(.6)
                    assert len(c.errors)>err,('Missing failure feedback',job,label)
                    assert not any(k==255 for k,p in c.received[mark:]),('False success',label)
                    assert repr(c.items)==snapshot and balances(c).get(1,0)==money,('Failure changed transaction',label)
                    return {'case':label,'errors':c.errors[err:],'no_consumption':True,'no_success_ack':True}
                boundaries=[reject(ids[job]+10,'missing_bound_material'),reject(21018,'unknown_material')]
                wrong=ids[(job+1)%7]+10;gm(c,f'additem {wrong} 1');boundaries.append(reject(wrong,'wrong_bound_class'))
                for stone in (ids[job]+10,ids[job]):gm(c,f'additem {stone} 3')
                if args.no_pool:
                    gm(c,'addmoney 1 10000')
                    boundaries.extend([reject(ids[job]+10,'no_eligible_bound_rune_at_level1'),reject(ids[job],'no_eligible_regular_rune_at_level1')])
                    result.setdefault('boundaries',[]).append({'class':job,'checks':boundaries})
                    continue
                if balances(c).get(1,0)<10000:boundaries.append(reject(ids[job],'insufficient_silver'))
                result.setdefault('boundaries',[]).append({'class':job,'checks':boundaries})
                for bound in (True,False):
                    stone=ids[job]+(10 if bound else 0)
                    if not bound:gm(c,'addmoney 1 10000')
                    before=balances(c).get(1,0);old=dict(c.items[key]);oldgroup=old['groups'][0] if old['groups'] else {'wash':0,'runes':{}}
                    amount=lambda:sum(i['dur'] for i in c.items.values() if i['template']==stone)
                    n=amount();assert n==3,('GM material preparation failed',job,stone,n)
                    mark=len(c.received);err=len(c.errors);request=struct.pack('<HBBi',70,*key,stone);c.game.send(request)
                    ack=c.wait(255,seconds=6);assert ack and len(ack)==6,('No WS255',job,stone,c.errors[err:])
                    c.drain(.15);changed=c.items[key];group=changed['groups'][0];rids=group['runes'];after=balances(c).get(1,0)
                    assert changed['guid_hex']==guid and amount()==n-1
                    assert before-after==(0 if bound else 10000),(before,after,stone)
                    assert tuple(struct.unpack_from('<HH',ack,2))==(rids.get('0',0),rids.get('1',0))
                    assert all(runes[r]['Class']==classes[job] and int(runes[r]['Level'])<=60 and int(runes[r]['Group'])<=1 for r in rids.values())
                    assert group['wash']==oldgroup['wash']+(0 if stone==21017 else 10000)
                    assert not c.errors[err:]
                    savedgroup=json.loads(json.dumps(group));c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,30) and c.wait(1004)
                    c.items.clear();c.enter();saved=next(i for i in c.items.values() if i['guid_hex']==guid);key=(saved['container'],saved['slot'])
                    assert saved['groups'][0]==savedgroup and amount()==n-1 and balances(c).get(1,0)==after
                    env['visit'](c,6771,147)
                    result['matrix'].append({'class':job,'role':c.role,'stone':stone,'bound':bound,'silver_before':before,'silver_after':after,'material_before':n,'material_after':n-1,'weapon':starters[job],'group':group,'ack':ack.hex(),'persistence':True,'success':True})
                    args.output.write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8');print(json.dumps(result['matrix'][-1]),flush=True)
            finally:
                if c:c.close()
        result['success']=True
    except BaseException as e:result['error']=str(e);raise
    finally:
        secrets.token_hex=original;args.output.write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8')
if __name__=='__main__':main()

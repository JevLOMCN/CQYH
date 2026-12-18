"""Owned-account WS double inscription acceptance; no counter/slot writes."""
from pathlib import Path
import argparse,ast,json,secrets,struct,sys,time

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--class-id',type=int,default=6);parser.add_argument('--runtime',type=Path,default=Path(r'D:\1.05\server-runtime-ws'))
    args=parser.parse_args();sys.path.insert(0,str(args.runtime))
    from probe_ws_functional_chain import Client
    from probe_ws_basics import gm,balances
    sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'WsSettingsSync'))
    import sync_basics as basic
    audit=Path(r'D:\1.05\compat-audit-20261127')
    root=args.runtime/'bin/commonconfig'
    env={'struct':struct,'ROOT':root,'scenes':{r['ConfigName']:int(r['SceneID']) for r in basic.load((root/'setting/scene.txt').read_bytes())[2] if r.get('SceneID','').isdigit()}}
    for filename,names in [('probe_ws_sorcerer_stone.py',('u16','u32','records')),('probe_two_recovered_rewards.py',('command','npc_spawn','visit'))]:
        tree=ast.parse((audit/filename).read_text(encoding='utf-8'))
        nodes=[n for n in tree.body if isinstance(n,ast.FunctionDef) and n.name in names]
        assert len(nodes)==len(names);exec(compile(ast.Module(body=nodes,type_ignores=[]),filename,'exec'),env)
    records=env['records'];visit=env['visit']
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    class Tracked(Client):
        def wait(self,wanted,seconds=8,predicate=lambda p:True):return super().wait(wanted,30 if wanted==1005 else seconds,predicate)
        def __init__(self):self.items={};super().__init__('dr',class_id=args.class_id)
        def track(self,k,p):
            super().track(k,p)
            if k in (17,35,128):
                for item in records(p,10 if k==17 else 41 if k==35 else 4):self.items[item['container'],item['slot']]=item
            elif k==130:self.items.pop((p[2],p[3]),None)
    c=None;result={'success':False,'owned_account_only':True,'no_counter_override':True,'gui_observed':False};started=time.monotonic()
    stone={0:21001,1:21002,2:21004,3:21005,4:21003,5:21006,6:21007}[args.class_id]
    bound=stone+10
    weapon_id={0:99900026,1:99900029,2:99900055,3:99900074,4:99900044,5:99900096,6:99900205}[args.class_id]
    job={0:'clsWarrior',1:'clsMage',2:'clsRogue',3:'clsArcher',4:'clsTaoist',5:'clsSpear',6:'clsSorcerer'}[args.class_id]
    try:
        c=Tracked();result['role']=c.role;result['class']=args.class_id
        for cmd in ('level 35',f'additem {weapon_id} 1',f'additem {stone} 500',f'additem {stone} 500',f'additem {stone} 201',f'additem {bound} 3','addmoney 1 12010000'):gm(c,cmd)
        result['npc']=visit(c,6771,147)
        assert sum(x['dur'] for x in c.items.values() if x['template']==stone)==1201,'Fixture material setup did not provide 1201 stones'
        weapon=next(x for x in c.items.values() if x['template']==weapon_id)
        key=(weapon['container'],weapon['slot']);guid=weapon['guid_hex']
        runes={int(r['RuneID']):r for r in basic.load((root/'setting/rune.txt').read_bytes())[2] if r.get('Class')==job}
        # Keep the test free of global refinement broadcasts.
        def wash(stone):
            c.game.send(struct.pack('<HBBi',70,*key,stone));ack=c.wait(255,5)
            assert ack is not None,('No refinement acknowledgement',c.errors[-4:])
            row=c.items[key];assert row['guid_hex']==guid
            group=row['groups'][0];ids=group['runes']
            assert struct.unpack_from('<HH',ack,2)==(ids.get('0',0),ids.get('1',0)),'Feedback differs from actual weapon'
            assert all(v in runes for v in ids.values())
            return dict(group)
        if bound==21017:
            wash(bound);group=wash(bound);assert group['wash']==0 and '1' not in group['runes']
            result['bound_does_not_increment']=True
        result['checkpoints']=[]
        for count in range(1,1202):
            group=wash(stone);assert group['wash']==count*10000
            if count<=1200:assert '1' not in group['runes'],'Second inscription opened before native maximum threshold'
            if count in (1,600,1200,1201):result['checkpoints'].append({'paid_washes':count,**group})
            if count%300==0:print(json.dumps({'paid_washes':count,'counter':group['wash']}),flush=True)
        ids=group['runes'];assert ids.get('0') and ids.get('1')
        assert runes[ids['0']]['SpellID']!=runes[ids['1']]['SpellID'],'Duplicate spell roots in two inscriptions'
        other=ids['1'];group=wash(bound)
        assert group['wash']==12010000+(0 if bound==21017 else 10000) and group['runes']['1']==other
        assert balances(c)[1]==0,'Paid refinement charged an unexpected amount'
        assert not any(x['template']==stone for x in c.items.values()),'Incorrect regular stone consumption'
        assert sum(x['dur'] for x in c.items.values() if x['template']==bound)==(0 if bound==21017 else 2),'Incorrect bound stone consumption'
        result['two_distinct_spell_roots']=True;result['bound_preserves_open_second_slot']=True
        ids=group['runes'];spell_ids=[int(runes[ids[str(i)]]['SpellID']) for i in range(2)]
        expected=[int(runes[ids[str(i)]]['RuneSlot']) for i in range(2)]
        # Rune-table eligibility and learning a spell have different level
        # requirements. Keep refinement at35, then equip on a valid level60 role.
        gm(c,'level 60')
        c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,30);assert c.wait(1004)
        c.items.clear();c.enter();result['fixture_equip_level']=60
        for spell in spell_ids:
            gm(c,f'forgetspell {spell}');gm(c,f'learnspell {spell} 0')
        def equip(on):
            c.game.send(struct.pack('<HBBBB',44,1,key[1],0,0) if on else struct.pack('<HBBBB',44,0,0,1,key[1]))
            assert c.wait(129);c.drain(.3)
        def check_active(values):
            # WS101 reports authoritative rune changes for active and passive
            # skills; WS18 restores the entire book on actual reentry.
            actual={}
            for kind,packet in c.received:
                if kind==18:
                    for at in range(12,len(packet),6):
                        actual[struct.unpack_from('<H',packet,at)[0]]=packet[at+4]
                elif kind==101 and len(packet)==6:
                    actual[struct.unpack_from('<H',packet,2)[0]]=packet[4]
            seen=[]
            for spell,value in zip(spell_ids,values):
                assert actual.get(spell)==value,('Authoritative rune state differs',spell,value,actual.get(spell))
                seen.append({'spell':spell,'rune_slot':value})
            return seen
        equip(True);result['equipped_spell_runes']=check_active(expected)
        equip(False);result['unequipped_spell_runes']=check_active([0,0])
        equip(True);check_active(expected)
        c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,30);assert c.wait(1004)
        c.items.clear();c.enter()
        saved=next(x for x in c.items.values() if x['guid_hex']==guid)
        assert saved['groups'][0]==group and saved['container']==0
        result['reentry_spell_runes']=check_active(expected);result['saved_weapon']=saved
        assert not c.errors;result.update(success=True,errors=[],seconds=time.monotonic()-started)
    except BaseException as error:result['error']=str(error);raise
    finally:
        if c:c.close()
        secrets.token_hex=original;args.output.write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8');print(json.dumps(result,ensure_ascii=False))
if __name__=='__main__':main()

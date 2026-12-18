"""Real WS interactions on a disposable owned role; no real role mutations."""
from pathlib import Path
import ast,json,secrets,struct,sys,traceback
sys.path.insert(0,r'D:\1.05\server-runtime-ws')
from probe_ws_functional_chain import Client
from probe_ws_basics import gm,balances
from audit_world_services import table,scn
ROOT=Path(r'D:\1.05\server-runtime-ws\bin\commonconfig')
OUT=Path(sys.argv[1])
scenes={r['ConfigName']:int(r['SceneID']) for r in table(ROOT/'setting/scene.txt') if r.get('SceneID','').isdigit()}
for file,names in [('probe_two_recovered_rewards.py',('command','npc_spawn','visit')),('probe_ws_sorcerer_stone.py',('u16','u32','records','inventory'))]:
    tree=ast.parse((Path(r'D:\1.05\compat-audit-20261127')/file).read_text(encoding='utf-8'))
    exec(compile(ast.Module(body=[n for n in tree.body if isinstance(n,ast.FunctionDef) and n.name in names],type_ignores=[]),file,'exec'))
def inventory(events):
    items={}
    for k,p in events:
        if k in (17,35,128):
            for row in records(p,10 if k==17 else 41 if k==35 else 4):items[row['container'],row['slot']]=row
        elif k==130:items.pop((p[2],p[3]),None)
        elif k==129:
            a,b=(p[2],p[3]),(p[4],p[5]);left,right=items.pop(a,None),items.pop(b,None)
            for item,key in ((left,b),(right,a)):
                if item is not None:item.update(container=key[0],slot=key[1]);items[key]=item
    return list(items.values())
def dialog(c):
    return [p[8:].split(b'\0')[0].decode('utf-8','replace') for k,p in c.received if k==167][-1:]
def select(c,option):
    c.game.send(struct.pack('<Hi',119,option));c.drain(.5)
def load(c,target):
    assert c.wait(41,seconds=10),'Teleport produced no scene41'
    c.game.send(struct.pack('<HH',642,0));assert c.wait(39,seconds=15)
    c.drain(1);assert c.scene==target,(c.scene,target)
def main():
    report={'success':False,'gui_verified':False,'owned_disposable_role_only':True};c=None
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Client('sv',class_id=6);report['role']=c.role;gm(c,'level 60');gm(c,'god 1');gm(c,'addmoney 1 100000')
        report['teleports']=[]
        for menu,option,target in [(1,24,102),(1,25,50),(1,26,231),(3,42,51),(3,44,60)]:
            info=visit(c,7119,147);root=dialog(c);select(c,menu);menu_text=dialog(c)
            c.game.send(struct.pack('<Hi',119,option));load(c,target)
            report['teleports'].append({'option':option,'map':c.scene,'root':root,'menu':menu_text})
        visit(c,6114,147);report['mystery_dialog']=dialog(c);before=balances(c)[1]
        c.game.send(struct.pack('<Hi',119,1));load(c,223);assert balances(c)[1]==before-10000
        report['mystery_teleport']=True
        visit(c,8611,143);text=''.join(dialog(c));report['statue_dialog']=text
        assert '雕像' in text and '魔虫' not in text and '兑换' not in text
        report['quest_npcs']=[]
        for template,mid in [(6766,146),(6155,143),(8237,102),(6609,102),(6117,223),(6118,223),(6228,223),(8461,143),(6760,143),(8239,123),(6421,111)]:
            report['quest_npcs'].append(visit(c,template,mid))
        report['bosses']=[]
        for template,mid in [(5273,55),(5657,66),(5283,244),(5148,231)]:
            # Bosses are hostile: only observe their real actor/template, never interact.
            sid,name,x,y,z=npc_spawn(template,mid)
            command(c,f'jump {sid} 0 {round((x-131072+y)/1.4142)} {round((y-x+131072)/1.4142)}')
            if c.scene!=sid:load(c,sid)
            c.drain(2)
            found=[{'object':obj,**n} for obj,n in c.npcs.items() if n.get('template')==template]
            assert found,(template,mid);report['bosses'].append({'map':mid,'template':template,'actors':found})
        report['normal_monster_combat']=[]
        npc_data={int(r['TemplateID']):r for r in table(ROOT/'setting/npc.txt') if r.get('TemplateID','').isdigit()}
        for mid in (50,51,60,231):
            name=next(name for name,id in scenes.items() if id==mid)
            points=[p for p in scn(ROOT/'scene'/name/(name+'.scn')) if any(npc_data.get(t,{}).get('ActorType')=='5' for t in p['templates'])]
            p=points[len(points)//2];x,y=p['x']/1024,p['y']/1024;c.npcs.clear()
            command(c,f'jump {mid} 0 {round((x-131072+y)/1.4142)} {round((y-x+131072)/1.4142)}')
            if c.scene!=mid:load(c,mid)
            c.drain(1)
            targets=[(obj,n) for obj,n in c.npcs.items() if npc_data.get(n.get('template'),{}).get('ActorType')=='5' and n.get('hp_percent',0)>0]
            assert targets,('No live normal monsters',mid)
            obj,n=min(targets,key=lambda pair:abs(pair[1]['x']-c.position[0])+abs(pair[1]['y']-c.position[1]))
            mark=len(c.received);c.game.send(struct.pack('<HHBBIHHH',34,3201,1,1,obj,n['x'],n['y'],0));c.drain(3)
            hits=[{'source':u32(p,2),'spell':u16(p,6),'target':u32(p,13),'delta':struct.unpack_from('<i',p,17)[0]} for k,p in c.received[mark:] if k==97]
            assert any(h['source']==c.role and h['target']==obj and h['delta']<0 for h in hits),('Normal combat caused no actual damage',mid,hits)
            report['normal_monster_combat'].append({'map':mid,'template':n['template'],'hits':hits})
        visit(c,6126,147);mark=len(c.received);c.game.send(struct.pack('<Hii',198,0,0));assert c.wait(293),'No rejection completion'
        report['forge_unaffordable']=[p.hex() for k,p in c.received[mark:] if k==293]
        for _ in range(4):gm(c,'additem 111001 500')
        report['forge_attempts']=[]
        visit(c,6126,147)
        for _ in range(10):
            before_items=inventory(c.received);before=sum(i['dur'] for i in before_items if i['template']==111001)
            mark=len(c.received);c.game.send(struct.pack('<Hii',198,0,0));ack=c.wait(293,seconds=5);assert ack,'Missing forge completion'
            c.drain(.3);after_items=inventory(c.received);after=sum(i['dur'] for i in after_items if i['template']==111001)
            assert before-after==90,(before,after)
            outcome,item,extra=struct.unpack_from('<iii',ack,2)
            if outcome:assert extra==8 and any(i['template']==item for i in after_items)
            report['forge_attempts'].append({'outcome':outcome,'item':item,'consumed':before-after})
            if {r['outcome'] for r in report['forge_attempts']}=={0,1}:break
        assert {r['outcome'] for r in report['forge_attempts']}=={0,1},'Both random outcomes not sampled'
        # Repeated bag/equipment operations after a reforge must remain authoritative.
        gm(c,'additem 99900199 1')
        weapon=next(i for i in inventory(c.received) if i['template']==99900199 and i['container']==1)
        mark=len(c.received);slot=weapon['slot']
        for _ in range(20):
            c.game.send(struct.pack('<HBBBB',44,1,slot,0,0));c.drain(.08)
            c.game.send(struct.pack('<HBBBB',44,0,0,1,slot));c.drain(.08)
        c.drain(1)
        swaps=[p for k,p in c.received[mark:] if k==129]
        assert len(swaps)==40,('Repeated clicks lacked authoritative swaps',len(swaps))
        current=inventory(c.received);assert len({i['guid_hex'] for i in current})==len(current)
        report['repeated_bag_equipment_swaps']=len(swaps)
        saved=inventory(c.received);c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,seconds=30);assert c.wait(1004)
        c.received.clear();c.enter();reloaded=inventory(c.received)
        assert sorted((i['guid_hex'],i['template'],i['dur']) for i in saved)==sorted((i['guid_hex'],i['template'],i['dur']) for i in reloaded)
        report['forge_save_reload']=True;report['errors']=c.errors;report['success']=True
    except Exception as exc:report['error']=str(exc);report['traceback']=traceback.format_exc();report['errors']=c.errors if c else []
    finally:
        if c:c.close()
        secrets.token_hex=original;OUT.write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(report,ensure_ascii=True));return 0 if report['success'] else 1
if __name__=='__main__':sys.exit(main())

"""Audit real server/WS item IDs and stage explicit seven-class exchange menus.

No client table mutation, account, SQL, or service lifecycle operation.
"""
from pathlib import Path
import sys,csv,io,json,re,hashlib,shutil,datetime,subprocess
R=Path(__file__).resolve().parents[3]
RT=Path('D:/1.05/releases/ws-release-20261201-v2/runtime/bin/commonconfig')
CL=Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config')
C=Path('D:/1.05/compat-audit-20261206/bicheng-seven')
sys.path.insert(0,str(R/'Server/Tools/WsSettingsSync'))
import ws_settings_sync as crypto
def sha(b):return hashlib.sha256(b).hexdigest()
def table(path,keys):
    txt,_,mode=crypto.source_text(path.read_bytes(),keys)
    rows=list(csv.DictReader(io.StringIO(txt),delimiter='\t'));key='ID' if 'ID' in rows[0] else 'TemplateID'
    result={}
    for row in rows:
        value=row.get(key,'')
        if not value.isdigit():continue
        if int(value) in result:
            # Existing unrelated duplicate rows are outside this targeted audit.
            # Relevant reward/material definitions must be unambiguous.
            watched={1500069,91185,111005,99900030,99900046,99900047,99900061,99900074,99900104,99900204,
                     99990512,99990522,99990532,99990542,99990552,99990562,99990572,
                     99990516,99990526,99990536,99990546,99990556,99990566,99990576,
                     99950013,99950023,99950033,99950073,99950083,99950093,99950103}
            assert int(value) not in watched,(path,value)
            continue
        result[int(value)]=row
    return result,mode
def main():
    C.mkdir(parents=True,exist_ok=True)
    keys=crypto.load_tables(Path('D:/客户端加解密/keys/ws_pos_tables.bin'),None)
    native,_=table(RT/'setting/item.txt',keys);gear,_=table(RT/'setting/item_armor.txt',keys)
    item,_=table(CL/'item.txt',keys);fast,_=table(CL/'item_fast.txt',keys)
    armor,_=table(CL/'item_armor.txt',keys);armor_fast,_=table(CL/'item_armor_fast.txt',keys)
    gift=[]
    for label,rows in [('server',native),('client_normal',item),('client_fast',fast)]:
        v=rows[1500069];assert v['Script']=='MingYunWuQi' and v['Name']=='命运武器礼包'
        assert v.get('DisplayIcon')=='Texture2D MMO_ItemIcon_Supplies.gift01'
        gift.append({'profile':label,'id':1500069,'name':v['Name'],'icon':v['DisplayIcon'],'script':v['Script']})
    classes=['战士','法师','道士','刺客','弓箭手','龙枪','妖师']
    masks=['clsWarrior','clsMage','clsTaoist','clsRogue','clsArcher','clsSpear','clsSorcerer']
    sets=[('赤月护肩',16,61,[99990512,99990522,99990532,99990542,99990552,99990562,99990572]),
          ('赤月护腕',17,71,[99990516,99990526,99990536,99990546,99990556,99990566,99990576]),
          ('三级披风',18,81,[99950013,99950023,99950033,99950073,99950083,99950093,99950103])]
    recipes=[];menus={}
    for part,enum,base,ids in sets:
        options=[]
        for cls,id in enumerate(ids):
            for rows in (gear,armor,armor_fast):assert id in rows,(part,id)
            assert masks[cls] in armor[id]['RequireClass'],(id,armor[id]['RequireClass'])
            assert masks[cls] in armor_fast[id]['RequireClass']
            name=armor[id]['Name'];options.append(f'<#SO:{base+cls}>{classes[cls]}·{name}<#SO/>')
            recipes.append({'option':base+cls,'category':part,'class':classes[cls],'material':111005,'count':100,'reward':id,'name':name,'client_normal_present':True,'client_fast_present':True})
        menus[enum]='兑换'+part+'：每件需要100苍月锦。请选择职业：<br>'+''.join(options)
        assert len(menus[enum].encode('utf8'))<1024
    weapons=[99900030,99900046,99900047,99900061,99900074,99900104,99900204]
    for id in weapons:assert id in gear and id in armor and id in armor_fast
    policy=(R/'Server/NewServer/inc/gameworld/ws_bicheng_policy.h').read_text('utf8')
    assert 'if(option==51)return {91185,1500069};' in policy
    for _,_,_,ids in sets:
        for id in ids:assert str(id) in policy
    method=(R/'Server/NewServer/src/gameworld/item/item_bag.cpp').read_text('utf8')
    body=method[method.index('INT32 CItemBag::ExchangeBichengItem('):method.index('// Upgrade equipment to the specified maximum level')]
    assert body.index('AddItem(reward,')<body.index('DeleteItemId(recipe.material,100,')
    assert 'return errItemBagFull' in body and 'GenerateItem(recipe.reward,1)' in body
    assert 'Include("script/item/ws_destiny.lua")' in (RT/'script/item/main.lua').read_text('utf8')
    assert 'AddDestinyWeapon(id,math.random(1,7))' in (RT/'script/item/ws_destiny.lua').read_text('utf8')
    # Only alter menu text and material-specific feedback. Preserve all option
    # IDs, costs and transactions already implemented in the production method.
    roots={'runtime':RT,'repository':R/'Server/NewServer/bin/commonconfig'}
    edits=[]
    for label,root in roots.items():
        bt=(root/'script/newai/6192/main.uh').read_text('utf8')
        main=(root/'script/newai/6192/main.lua').read_text('utf8')
        assert 'Include("script/newai/6192/ws_exchange.lua")' in main
        for v in recipes:assert f'WsBichengExchange{v["option"]}' in bt
        for rel in ('script/stringtable/stringtable.lh','script/newai/6192/ws_exchange.lua'):
            dest=root/rel;before=dest.read_bytes();s=before.decode('utf-8-sig')
            if rel.endswith('stringtable.lh'):
                for enum,menu in menus.items():
                    pattern=r'(enum\s*=\s*"strAI6192_'+str(enum)+r'"\s*,\s*str\s*=\s*")[^"]*(")'
                    s,n=re.subn(pattern,lambda m:m[1]+menu+m[2],s);assert n==1
            else:
                s=s.replace('"兑换材料不足，需要100个对应材料。"','(option==51 and "幸运币不足，需要100个幸运币。" or "苍月锦不足，需要100个苍月锦。")')
                s=s.replace('role:GetScene():Say(role:GetObjID(),cltTvShow,"兑换成功，物品已放入包裹。")','role:GetScene():Say(role:GetObjID(),cltTvShow,option==51 and "兑换成功，命运武器礼包已放入包裹，右键打开可获得本职业命运武器。" or "兑换成功，所选职业附件已放入包裹。")')
            after=(b'\xef\xbb\xbf' if before.startswith(b'\xef\xbb\xbf') else b'')+s.encode('utf8')
            temp=C/'candidate'/label/rel;temp.parent.mkdir(parents=True,exist_ok=True);temp.write_bytes(after)
            parse=C/(label+'-'+Path(rel).name);parse.write_text(s,encoding='utf8')
            result=subprocess.run([str(R/'Server/NewServer/src/gameworld/script/luac.exe'),'-p',str(parse)],capture_output=True)
            assert result.returncode==0,result.stderr
            edits.append({'label':label,'path':rel,'target':str(dest),'before':sha(before),'after':sha(after)})
    backup=C/('backup-'+datetime.datetime.now().strftime('%Y%m%d-%H%M%S'))
    for e in edits:
        dest=Path(e['target']);assert sha(dest.read_bytes())==e['before']
        b=backup/e['label']/e['path'];b.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(dest,b)
    for e in edits:shutil.copy2(C/'candidate'/e['label']/e['path'],e['target'])
    report={'branch':'codex/ws-sync-105','recipes':recipes,'destiny_exchange':{'option':51,'material':91185,'count':100,'reward':1500069,'quantity':1,'profiles':gift},'destiny_weapons':[{'class':classes[i],'id':id,'name':armor[id]['Name']} for i,id in enumerate(weapons)],'native_delivery':'GenerateItem -> successful AddItem -> DeleteItemId; delivery rejection does not consume material','client_tables_changed':False,'server_services_started':False,'remote_touched':False,'live_verified':False,'gui_verified':False,'backup':str(backup),'files':edits}
    (C/'audit-and-deployment.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf8')
    print('21 recipes + gift1500069 + seven destiny weapons present; menus and feedback updated locally; client files unchanged')
if __name__=='__main__':main()

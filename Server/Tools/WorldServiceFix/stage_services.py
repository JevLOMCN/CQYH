"""Stage reviewable service scripts without changing the live runtime."""
from pathlib import Path
import json,sys
from audit_world_services import table,scn,crypto
from fix_city_talent_20261206 import row_patch
ROOT=Path(r'D:\1.05\server-runtime-ws\bin\commonconfig')
OUT=Path(r'D:\1.05\compat-audit-20261127\world-services-candidate-20261129')
def read(p): return crypto.decode_text((ROOT/p).read_bytes())[0]
def write(p,s):
    target=OUT/p;target.parent.mkdir(parents=True,exist_ok=True)
    encoding=crypto.decode_text((ROOT/p).read_bytes())[1] if (ROOT/p).exists() else 'utf-8'
    target.write_text(s,encoding=encoding)
def node(option,xyz,mapid,level=0,cost=0):
    checks=(f'{{batRoleCheckLevel,param={{boGTE,{level}}}}},' if level else '')+(f'{{batRoleCheckMoney,param={{boGTE,1,{cost}}}}},' if cost else '')
    charge=f'{{batRoleSubMoney,param={{tarRole,1,{cost}}}}},' if cost else ''
    success='{batSequencer,'+checks+'{batRoleTeleport,param={'+','.join(map(str,(*xyz,mapid)))+'}},'+charge+'}'
    return '{batSequencer,{batRoleCheckInteractOption,param={'+str(option)+'}},{batSelector,'+success+',{batRoleOpenDialog,param={strAI6528_99,30000,0,0}}}},'
def submenu(option,text,routes):
    return f'{{batSequencer,{{batRoleCheckInteractOption,param={{{option}}}}},{{batRoleOpenDialog,param={{{text},50000,0,0}}}},{{batSelector,'+''.join(node(*r) for r in routes)+'}},'
def main():
    gates={str(scene):{'MinPlayerLevel':level,'MinPortalLevel':level} for scene,level in [(102,40),(50,46),(231,44)]}
    write('setting/scene.txt',row_patch(read('setting/scene.txt').encode('utf-8'),'SceneID',gates).decode('utf-8'))
    scenes={int(r['SceneID']):r for r in table(ROOT/'setting/scene.txt') if r.get('SceneID','').isdigit()}
    city=[]
    for option,mapid,npc in [(24,102,7119),(25,50,6351),(26,231,6221)]:
        name=scenes[mapid]['ConfigName'];points=scn(ROOT/'scene'/name/(name+'.scn'))
        p=next(p for p in points if npc in p['templates'])
        nx,ny,z=[p[k]/1024 for k in ('x','y','z')]
        ox=round((nx-131072+ny)/1.4142);oy=round((ny-nx+131072)/1.4142)
        city.append((option,(ox,oy,round(z)),mapid,{102:40,50:46,231:44}[mapid],0))
    city=[(21,(25900,56800,10000),142),(22,(39100,55300,6144),147),(23,(62700,47900,43776),143)]+city
    beginner=[(31,(12800,50500,10000),145,8,1000),(32,(14000,12800,51196),144,10,1500),(33,(58000,78200,19055),146,17,2000),(34,(75600,22700,27971),148,22,2000),(35,(56200,21000,7280),149,25,2500)]
    advanced=[(41,(21000,14300,3622),180,30,3000),(42,(27000,10400,8208),51,50,3500),(44,(25100,43500,2064),60,50,5000),(45,(24500,68200,4568),187,35,5000)]
    write('script/newai/6528/main.uh','evtAIInteract={batSequencer,{batRoleOpenDialog,param={strAI6528_1,50000,0,0}},{batSelector,'+submenu(1,'strWorldCities',city)+submenu(2,'strAI6528_3',beginner)+submenu(3,'strWorldAdvanced',advanced)+'}};\n')
    path='setting/new_ai.txt';lines=read(path).splitlines();headers=lines[0].split('\t')
    for i,line in enumerate(lines[1:],1):
        fields=line.split('\t')
        if len(fields)>headers.index('AIID') and fields[headers.index('AIID')]=='7119':
            fields[headers.index('Head')]='LT';fields[headers.index('ScriptName')]='6528';lines[i]='\t'.join(fields)
        if len(fields)>headers.index('AIID') and fields[headers.index('AIID')] in ('5657','8237','6155'):
            fields[headers.index('ScriptName')]='default';lines[i]='\t'.join(fields)
    existing=[line.split('\t') for line in lines[1:] if len(line.split('\t'))>headers.index('AIID') and line.split('\t')[headers.index('AIID')]=='9000']
    assert not existing or (existing[0][headers.index('ScriptName')]=='default' and existing[0][headers.index('LiveTime')]=='0')
    fields=next(line.split('\t') for line in lines[1:] if len(line.split('\t'))>headers.index('AIID') and line.split('\t')[headers.index('AIID')]=='6766')
    fields[headers.index('AIID')]='9000';fields[headers.index('ScriptName')]='default';fields[headers.index('LiveTime')]='0'
    if not existing:lines.append('\t'.join(fields))
    write(path,'\n'.join(lines)+'\n')
    write('script/newai/6114_YouLingWai/main.uh','evtAIInteract={batSequencer,{batRoleOpenDialog,param={strWorldNether,30000,0,0}},{batRoleCheckInteractOption,param={1}},{batSelector,{batSequencer,{batRoleCheckMoney,param={boGTE,1,10000}},{batRoleTeleport,param={23500,13400,6000,223}},{batRoleSubMoney,param={tarRole,1,10000}}},{batRoleOpenDialog,param={strWorldNetherFail,30000,0,0}}}};\n')
    p='script/newai/6126_ChongZhu/main.uh';write(p,read(p).replace('50163','strWorldForge').replace('50090','strWorldForgeLevel'))
    p='script/newai/6126_ChongZhu/main.lua';s=read(p)
    if 'script/stringtable/stringtable.lh' not in s:s='Include("script/stringtable/stringtable.lh")\n'+s
    write(p,s)
    p='script/newai/8611/main.uh';s=read(p).replace('666810','strWorldStatue').replace('666757','strWorldStatueFail')
    if 'Record_Top' not in s:s=s.replace('{ batRoleErectStatue },','{ batRoleErectStatue },\n                    { Record_Top },')
    write(p,s)
    p='script/newai/8611/main.lua';s=read(p).replace('\t\tTop_Power = role_power;','')
    if 'function Record_Top' not in s:s=s.replace('Include("script/newai/sub_tree/sub_tree.lh")','function Record_Top(owner)\n local role = g_oGameWorld:FindValidRole(get_ctx_role_id());\n Top_Power = role:GetPow();\n return brvSuccess;\nend\n\nInclude("script/newai/sub_tree/sub_tree.lh")')
    write(p,s)
    strings={
      'strWorldCities':'城市传送！<#SO:21>边界村<#SO/><#SO:22>盟重省<#SO/><#SO:23>比奇省<#SO/><#SO:24>白日门（40级）<#SO/><#SO:25>苍月岛（46级）<#SO/><#SO:26>魔龙城（44级）<#SO/>',
      'strWorldAdvanced':'高级区域传送！<#SO:41>祖玛寺庙（30级）3000金币<#SO/><#SO:42>骨魔一层（50级）3500金币<#SO/><#SO:44>牛魔一层（50级）5000金币<#SO/><#SO:45>丛林迷宫（35级）5000金币<#SO/>',
      'strWorldNether':'前往幽冥海需要10000金币。<#SO:1>传送到幽冥海<#SO/>',
      'strWorldNetherFail':'传送失败，请检查金币余额和传送条件。需要10000金币。',
      'strWorldForge':'使用装备碎片可以重铸装备，重铸有成功和失败的概率，碎片会按次消耗。<#UI:EquipRemake>装备重铸<#UI/>',
      'strWorldForgeLevel':'装备重铸需要达到25级。',
      'strWorldStatue':'这里可以树立个人雕像。需要符合沙巴克城主雕像资格，且战斗力超过当前纪录。<#SO:1>树立我的雕像<#SO/>',
      'strWorldStatueFail':'未能树立雕像，请检查城主资格、战斗力与所需费用。'}
    p='script/stringtable/stringtable.lh';s=read(p);at=s.rfind('};');assert at>0
    entries=''.join('{enum='+json.dumps(k)+',str='+json.dumps(v,ensure_ascii=False)+'},\n' for k,v in strings.items() if 'enum='+json.dumps(k) not in s);write(p,s[:at]+entries+s[at:])
    print(json.dumps({'stage':str(OUT),'city_routes':city,'advanced_routes':advanced},ensure_ascii=False))
if __name__=='__main__':main()


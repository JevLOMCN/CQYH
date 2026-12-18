"""Offline configuration and actual Lua execution, without a game or account session."""
import ctypes as C
import os
from pathlib import Path
from collections import defaultdict
import stage_testing_shop_npc_20261202 as stage

base=stage.BASE;candidate=stage.SERVER
old,_=stage.load(base/'setting/shop.txt');new,_=stage.load(candidate/'setting/shop.txt')
groups=defaultdict(list)
for _,row in new.rows():
    if row.get('ShopID') in {'1','4','6','7','24','34'}:groups[row['ShopID']].append(row)
pairs=0
for rows in groups.values():
    rows.sort(key=lambda r:int(r['Index']))
    assert len({r['Index'] for r in rows})==len(rows)
    for i,row in enumerate(rows):
        if row.get('CostItemID1')=='MONEYTYPE_01':
            twin=rows[i+1];assert twin['CostItemID1']=='MONEYTYPE_02'
            for key in row:
                if key not in {'Index','CostItemID1'}:assert row[key]==twin[key],key
            pairs+=1
assert pairs==132
npc,_=stage.load(candidate/'setting/npc.txt');r=next(r for _,r in npc.rows() if r.get('TemplateID')=='6476')
assert (r['NameID'],r['AIData'],r['ClientTemplateID'])==('活动任务','6476','6476')
ai,_=stage.load(candidate/'setting/new_ai.txt');r=next(r for _,r in ai.rows() if r.get('AIID')=='6476')
assert r['ScriptName']=='default' and all(r[k]=='0' for k in ['WalkSpeed','RunSpeed','WanderRange','CanRun','AlwaysRun'])
# No map record is deleted or appended: the existing 6476 safe-zone point remains.
assert not (candidate/'scene').exists()

dll_dir=base.parent
handle=os.add_dll_directory(str(dll_dir))
lua=C.CDLL(str(dll_dir/'lua64.dll'))
lua.luaL_newstate.restype=C.c_void_p;lua.luaL_openlibs.argtypes=[C.c_void_p]
lua.luaL_loadstring.argtypes=[C.c_void_p,C.c_char_p];lua.luaL_loadstring.restype=C.c_int
lua.lua_tolstring.argtypes=[C.c_void_p,C.c_int,C.c_void_p];lua.lua_tolstring.restype=C.c_char_p
lua.lua_close.argtypes=[C.c_void_p]
pcall=getattr(lua,'lua_pcall',None)
if pcall:pcall.argtypes=[C.c_void_p,C.c_int,C.c_int,C.c_int]
else:pcall=lua.lua_pcallk;pcall.argtypes=[C.c_void_p,C.c_int,C.c_int,C.c_int,C.c_longlong,C.c_void_p]
helper=(candidate/'script/create_role/test_mode.lua').read_text(encoding='utf-8')
birth=(candidate/'script/create_role/main.lua').read_text(encoding='utf-8-sig')
flows=0
for enabled in (False,True):
    for cls in range(1,8):
        state=lua.luaL_newstate();lua.luaL_openlibs(state)
        code='''
LoadPackage=function()end;Include=function()end;
clsWarrior=1;clsMage=2;clsTaoist=3;clsRogue=4;clsArcher=5;clsSpear=6;clsSorcerer=7;
MONEYTYPE_02=1;MONEYTYPE_04=3;MONEYLOG_BIRTH=1;
local calls={};local wallet={};local mock={};setmetatable(mock,{__index=function()return function()return mock end end});
function mock:GetMoney(currency)return wallet[currency] or 0 end
function mock:SetMoney(currency,amount)wallet[currency]=amount;calls[#calls+1]={currency,amount};return 1 end
function mock:AddMoney(currency,amount)wallet[currency]=(wallet[currency] or 0)+amount;calls[#calls+1]={currency,amount};return 1 end
local role={GetClass=function()return CLASS end,GetSex=function()return 1 end,GetItemBag=function()return mock end,GetQuestList=function()return mock end};
setmetatable(role,{__index=function()return function()return mock end end});
io.open=function(path,mode)if mode=='a' then return nil end;return {read=function()return FLAG end,close=function()end}end;
'''.replace('CLASS',str(cls)).replace('FLAG','"1"' if enabled else '"0"')+helper+'\n'+birth+'\nmain(role);\n'
        code+=('assert(#calls==2);assert(calls[1][1]==3 and calls[1][2]==10000);assert(calls[2][1]==1 and calls[2][2]==50000000);' if enabled else 'assert(#calls==0);')
        try:
            result=lua.luaL_loadstring(state,code.encode('utf-8'))
            if not result:result=pcall(state,0,0,0) if hasattr(lua,'lua_pcall') else pcall(state,0,0,0,0,None)
            assert result==0,(enabled,cls,lua.lua_tolstring(state,-1,None))
            flows+=1
        finally:lua.lua_close(state)
print(f'PASS: {pairs} adjacent silver/gold pairs; stationary quest NPC; {flows} actual Lua birth flows (7 classes, switch OFF/ON). No game/database modified.')

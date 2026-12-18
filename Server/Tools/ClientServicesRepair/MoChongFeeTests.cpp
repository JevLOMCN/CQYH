extern "C" {
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
}
#include <cstdio>
int main(int argc,char** argv){auto* L=luaL_newstate();luaL_openlibs(L);
 const char* setup=R"LUA(
 brvSuccess=1;brvFail=0;errSuccess=nil;cltNormal=0;MONEYLOG_TELEPORT_PLATFORM=0
 function Include(...) end function LoadPackage(name) if name=="error_def.pkg" then errSuccess=0 end end function get_ctx_role_id() return 1 end
 gold=0;calls=0;vars={[232]=os.time(),[1022]=0};last=''
 bag={GetMoney=function() return gold end,SubMoney=function(self,t,n) if gold<n then return 1 end gold=gold-n;calls=calls+1;return 0 end}
 role={GetVariable=function(self,k) return vars[k] or 0 end,SetVariable=function(self,k,v) vars[k]=v end,GetItemBag=function() return bag end,GetObjID=function() return 1 end,Say=function(self,id,c,text) last=text end}
 CGameWorld={GetInstance=function() return {FindValidRole=function() return role end} end}
 )LUA";
 if(luaL_dostring(L,setup)||luaL_dofile(L,argv[1])){std::puts(lua_tostring(L,-1));return 1;}
 const char* tests=R"LUA(
 assert(errSuccess==0,'production script must explicitly load error_def.pkg')
 -- Reproduce the old result mismatch after the successful debit.
 errSuccess=nil;gold=1000000;assert(SubItem(0)==brvFail and gold==500000 and calls==1)
 LoadPackage('error_def.pkg');calls=0;gold=499999;assert(CheckEnterCondition(0)==brvFail);assert(SubItem(0)==brvFail and calls==0 and gold==499999);EntryFailure(0);assert(string.find(last,'金币不足',1,true))
 gold=500000;assert(CheckEnterCondition(0)==brvSuccess);assert(SubItem(0)==brvSuccess and calls==1 and gold==0)
 gold=700000;vars[1022]=1;assert(CheckEnterCondition(0)==brvFail and calls==1 and gold==700000);EntryFailure(0);assert(string.find(last,'次数已用完',1,true))
 gold=500000;vars[1022]=0;vars[232]=os.time();local jumps=0
 if CheckEnterCondition(0)==brvSuccess and SubItem(0)==brvSuccess then jumps=jumps+1;vars[1022]=1 end
 assert(jumps==1 and gold==0 and calls==2)
 gold=500000;assert(CheckEnterCondition(0)==brvFail and gold==500000 and calls==2)
 print('8 targeted Lua dependency/debit/daily-limit checks passed; teleport branch reached with stub, not live map acceptance')
 )LUA";
 if(luaL_dostring(L,tests)){std::puts(lua_tostring(L,-1));return 1;}lua_close(L);return 0;}

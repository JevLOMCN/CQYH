from pathlib import Path
import re,json
r=Path(__file__).resolve().parents[3];c=Path(r'D:/1.05/compat-audit-20261203/bicheng');n=c/'native'
# Extract actual new production methods and equip/unequip attribute blocks.
s=(r/'Server/NewServer/src/gameworld/item/item_bag.cpp').read_text(encoding='utf-8');body=s[s.index('INT32 CItemBag::AddDestinyWeapon('):s.index('// Upgrade equipment to the specified maximum level',s.index('INT32 CItemBag::AddDestinyWeapon('))]
pre=r'''
#include <map>
#include <iostream>
#include <cassert>
#include "ws_bicheng_policy.h"
using INT32=int;using BOOL=bool;
#define FALSE false
#define LOG_CHECK_ERROR(x) assert(x)
enum{errSuccess=1,errItemUnknown=2,errItemCannotUse,errItemRoleDead,errItemStall,errItemTrading,errItemBagFull,errFreeMode,errNpcNotFound,errItemNotEnough,CMS_STALL=99,CONSLOT_DEFAULT=1,ITEMTYPE_EQUIP=2,ITEMLOG_ADD_DESTINY_WEAPON=3,ITEMLOG_SCRIPT=4,IDENTIFY_TYPE_YES=1};
enum{catMaxPhyAtk,catMaxMagAtk,catMaxTaoAtk,catMaxStabAtk,catMaxArcheryAtk};
struct ItemInfo{int m_byLevelupTimes{},m_byLevelupPhyPoint{},m_byLevelupMagPoint{},m_byLevelupTaoPoint{},m_byLevelupTypeHidden{},m_byLevelupPointHidden{},m_byIdentified{},m_byConSlot{1},m_byItemSlot{};};
struct Template{int m_nTemplateID{},m_byType{ITEMTYPE_EQUIP};};
struct Item{Template data;Template*m_pTemplate{&data};ItemInfo m_iteminfo;};
struct NPCData{int nTemplateID{6192};};struct NPC{NPCData data;NPCData*GetNpcData(){return &data;}};
struct CGameWorld{NPC npc;bool exists{true};static CGameWorld&GetInstance(){static CGameWorld v;return v;}NPC*FindNpc(int){return exists?&npc:nullptr;}};
struct Trade{bool active{};bool IsTrading(){return active;}};
struct Role{int cls{},move{},interact{errSuccess};bool dead{},free{};Trade trade;int GetClass(){return cls;}bool IsDead(){return dead;}bool IsFreeMode(){return free;}int GetMoveState(){return move;}Trade*GetTrade(){return &trade;}int GetInteractNpc(){return 1;}int CanInteract(NPC*){return interact;}};
struct CItemMgr{int created{},destroyed{};bool fail{};static CItemMgr&GetInstance(){static CItemMgr x;return x;}Item*GenerateItem(int id,int){if(fail)return nullptr;auto*p=new Item;p->data.m_nTemplateID=id;++created;return p;}BOOL DestroyItem(Item*p){++destroyed;delete p;return true;}};
struct Attr{int values[5]{};void AddAttrA(void*,int attr,int amount){values[attr]+=amount;}};
struct Character{Attr a;Attr&GetAttrList(){return a;}};
struct Equipment:Item{void Apply(Character*c);void Remove(Character*c);};
struct CItemBag{Role role;Role*m_pOwner{&role};int material{100},slots{1},charged{},seenLevel{},seenPoints{};bool failAdd{},failDelete{};Item*received{};
 int GetFreeSlots(int){return slots;}int GetItemCount(int,int){return material;}
 int AddItem(Item*p,int,int){if(failAdd)return errItemBagFull;received=p;p->m_iteminfo.m_byItemSlot=5;seenLevel=p->m_iteminfo.m_byLevelupTimes;seenPoints=p->m_iteminfo.m_byLevelupPhyPoint+p->m_iteminfo.m_byLevelupMagPoint+p->m_iteminfo.m_byLevelupTaoPoint;return errSuccess;}
 int DeleteItemId(int,int count,int,int,int){if(failDelete)return errItemNotEnough;material-=count;charged+=count;return errSuccess;}
 int DeleteItemPos(int,int,int,int,int){CItemMgr::GetInstance().DestroyItem(received);received=nullptr;return errSuccess;}
 ~CItemBag(){delete received;}
 int AddDestinyWeapon(int,int);int ExchangeBichengItem(int);
};
'''
item=(r/'Server/NewServer/src/gameworld/item/item.cpp').read_text(encoding='utf-8')
blocks=[]
for start in ['void Item::OnEquip(', 'void Item::OnUnEquip(']:
 a=item.index('    //Upgrade attributes',item.index(start));b=item.index('\n\n',a);blocks.append(item[a:b])
# Use the actual production blocks, rather than a parallel reimplementation of attribute mapping.
code=pre+body+'\nvoid Equipment::Apply(Character*c){'+blocks[0]+'}\nvoid Equipment::Remove(Character*c){'+blocks[1]+'}\n'
code+=r'''
int main(){int checks=0;
 for(int cls=0;cls<7;++cls)for(int lv=1;lv<=7;++lv){CItemBag b;b.role.cls=cls;const int id=cqyh::bicheng::Weapon(cls);assert(b.AddDestinyWeapon(id,lv)==errSuccess);assert(b.seenLevel==lv&&b.seenPoints==lv);++checks;
 Equipment e;e.data.m_nTemplateID=id;e.m_iteminfo=b.received->m_iteminfo;Character c;e.Apply(&c);for(int a=0;a<5;++a){assert(c.a.values[a]==(a==cqyh::bicheng::Attribute(cls)?lv:0));++checks;}e.Remove(&c);for(int v:c.a.values){assert(v==0);++checks;}}
 for(int option=0;option<100;++option){CItemBag b;auto recipe=cqyh::bicheng::Exchange(option);int ret=b.ExchangeBichengItem(option);if(recipe.reward){assert(ret==errSuccess&&b.material==0&&b.charged==100&&b.received->data.m_nTemplateID==recipe.reward);}else assert(ret!=errSuccess&&b.charged==0&&!b.received);++checks;}
 for(int boundary=0;boundary<10;++boundary){CItemBag b;auto& world=CGameWorld::GetInstance();world.exists=true;world.npc.data.nTemplateID=6192;
 switch(boundary){case 0:b.role.dead=true;break;case 1:b.role.free=true;break;case 2:b.role.move=CMS_STALL;break;case 3:b.role.trade.active=true;break;case 4:b.material=99;break;case 5:b.slots=0;break;case 6:b.failAdd=true;break;case 7:world.exists=false;break;case 8:world.npc.data.nTemplateID=6791;break;case 9:b.failDelete=true;break;}
 const int before=b.material;assert(b.ExchangeBichengItem(61)!=errSuccess&&!b.received&&b.material==before&&b.charged==0);++checks;world.exists=true;world.npc.data.nTemplateID=6192;}
 for(int boundary=0;boundary<6;++boundary){CItemBag b;int id=cqyh::bicheng::Weapon(0),lv=3;switch(boundary){case 0:id=cqyh::bicheng::Weapon(1);break;case 1:lv=0;break;case 2:lv=8;break;case 3:b.slots=0;break;case 4:b.failAdd=true;break;case 5:CItemMgr::GetInstance().fail=true;break;}assert(b.AddDestinyWeapon(id,lv)!=errSuccess&&!b.received);CItemMgr::GetInstance().fail=false;++checks;}
 std::cout<<checks<<" actual native destiny/exchange/equip rollback checks passed\n";
}
'''
(n/'native-test.cpp').write_text(code,encoding='utf-8')
(n/'native-test.cmd').write_text(f'''@echo off
call "C:\\Program Files\\Microsoft Visual Studio\\2022\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat" -vcvars_ver=14.43 >nul
cd /d "{n}"
cl /nologo /std:c++20 /EHsc /source-charset:utf-8 /execution-charset:gbk /I"{r}/Server/NewServer/inc/gameworld" native-test.cpp /Fe:native-test.exe
if errorlevel 1 exit /b 1
native-test.exe
exit /b %errorlevel%
''',encoding='utf-8')
# Actual Lua functions: all seven classes, every RNG endpoint/value, propagate failure so a box isn't consumed.
lua=r'''
local passed=0
errSuccess=1;errItemCannotUse=1806;errItemBagFull=1793
local root='D:/1.05/1.05CQYH/CQYH/Server/NewServer/bin/commonconfig/'
local expected={99900030,99900046,99900047,99900061,99900074,99900104,99900204}
local cls,level,fail=0,1,false
local bag={AddDestinyWeapon=function(self,id,lv)assert(id==expected[cls+1] and lv==level);return fail and errItemBagFull or errSuccess end}
local role={GetClass=function()return cls end,GetItemBag=function()return bag end}
math.random=function(a,b)assert(a==1 and b==7);return level end
assert(loadfile(root..'script/item/ws_destiny.lua'))()
assert(DestinyWeapon==MingYunWuQi)
for cl=0,6 do cls=cl;for lv=1,7 do level=lv;assert(MingYunWuQi({},role)==errSuccess);passed=passed+1 end end
fail=true;assert(MingYunWuQi({},role)==errItemBagFull);passed=passed+1
cls=7;assert(MingYunWuQi({},role)==errItemCannotUse);passed=passed+1
assert(MingYunWuQi(nil,role)==errItemCannotUse)
-- Parse real NPC main.uh, with non-exchange abilities provided by existing stubs.
function Include()end;function LoadPackage()end
brvFail=0;brvSuccess=1;brvRunning=2;cltTvShow=1
CGameWorld={GetInstance=function()return {FindValidRole=function()return role end}end}
function get_ctx_role_id()return 1 end
local selected
bag.ExchangeBichengItem=function(self,id)selected=id;return errSuccess end
role.GetScene=function()return {Say=function()end}end;role.GetObjID=function()return 1 end
assert(loadfile(root..'script/newai/6192/ws_exchange.lua'))()
for _,base in ipairs({61,71,81})do for id=base,base+6 do assert(_G['WsBichengExchange'..id]()==brvSuccess and selected==id);passed=passed+1 end end
assert(WsBichengExchange51()==brvSuccess and selected==51)
assert(loadfile(root..'script/newai/6192/main.uh'))()
assert(loadfile(root..'script/newai/6192/main.lua')) -- syntax only: other NPC methods aren't part of this fixture
assert(loadfile(root..'script/stringtable/stringtable.lh'))
print(passed..' production Lua gift and NPC dispatch checks passed')
'''
(n/'lua-test.lua').write_text(lua,encoding='utf-8')
print('Native, Lua and full Gate checks prepared')

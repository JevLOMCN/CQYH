"""Compile the actual RuneItem method against transaction-observing test doubles.

No server is started. The generated harness uses the production method text,
so failure paths, costs, equipment callbacks and progression are exercised.
"""
from pathlib import Path
import subprocess

ROOT=Path(__file__).resolve().parents[4]
OUT=Path(r'D:\1.05\compat-audit-20261205\weapon-crafting\rune-transactions')
OUT.mkdir(parents=True,exist_ok=True)
source=(ROOT/'Server/NewServer/src/gameworld/item/item_bag.cpp').read_text(encoding='utf-8-sig')
start=source.index('INT32 CItemBag::RuneItem(')
end=source.index('// Advanced inscription refinement',start)
method=source[start:end]
preamble=r'''
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <algorithm>
#include "ws_rune_material_policy.h"
typedef int INT32; typedef unsigned char UINT8; typedef bool BOOL;typedef unsigned UINT32;typedef unsigned long long UINT64;
const bool FALSE=false;
enum { errSuccess=1,errItemUnknown=2,errNpcNotFound,errNpcNoSuchFunction,errItemStall,
errItemTrading,errItemInvalidPos,errItemNotFound,errItemRuneError,errItemTypeMismatch,errItemUnsatisfied,errItemCannotUse,errItemNotEnoughMoneytype02,
errItemRuneNotEnoughMaterial,errGuildNotEnoughContribution,
vlLevel2=2,CMS_STALL=9,ITEMTYPE_EQUIP=1,ITEMSUBTYPE_EQUIP_WEAPON=1,
MONEYTYPE_02=2,MONEYTYPE_GUILD=3,CONSLOT_EQUIPPED=1,NES_MAIN_HAND=0,
RUNE_ITEM_COST=10000,GUILD_RUNE_COST=5,RUNE_ROOT_NORMAL=2500,
RUNE_ITEMID_WARRIOR_1=21001,RUNE_ITEMID_MAGE_1=21002,RUNE_ITEMID_TAOIST_1=21003,
RUNE_ITEMID_WARRIOR_2=21011,RUNE_ITEMID_MAGE_2=21012,RUNE_ITEMID_TAOIST_2=21013,
RUNE_ROOT_NORMAL_Warrior=10314,RUNE_ROOT_NORMAL_Mage=25311,RUNE_ROOT_NORMAL_Taoist=30011,
clsWarrior=0,clsMage=1,clsTaoist=4,clsSorcerer=6,rrrNormal=0,
ITEMLOG_RUNE=1,MONEYLOG_RUNE=1,MONEYLOG_INVALID=0,essItemRuneSuccess=1,cctGroup=1,cltTvShow=1};
#define LOG_PROCESS_ERROR_RET_CODE(x,c) do{if(!(x))return c;}while(0)
#define PROCESS_ERROR_RET_CODE LOG_PROCESS_ERROR_RET_CODE
#define LOG_PROCESS_ERROR(x) LOG_PROCESS_ERROR_RET_CODE(x,errItemRuneError)
#define PROCESS_ERROR(x) LOG_PROCESS_ERROR(x)
#define LOG_CHECK_ERROR(x) ((void)0)
void strxcpy(char*d,const char*s,int n){std::snprintf(d,n,"%s",s);}
int rootClass=0;
struct RUNE_DATA{int nBroadCast=0,nHandbookType=0,nHandbookIndex=0,nClass=0,nRuneID=32001,nSpellID=1,nGroup=0,nRarity=1,nPriority=0;};
struct Template{int m_byType=ITEMTYPE_EQUIP,m_bySubType=ITEMSUBTYPE_EQUIP_WEAPON,m_byLog=0,m_nTemplateID=1;};
struct EQUIP_DATA:Template{unsigned m_dwSecondRuneCostMax=12000000;};
struct ItemInfo{int m_nCurDur=1,m_dwCostMoney=123,m_wRune[2]={0,0};};
struct Item{EQUIP_DATA data;Template*m_pTemplate=&data;ItemInfo m_iteminfo;int unequips=0,equips=0;
 template<class...A>void OnUnEquip(A...){++unequips;}template<class...A>void OnEquip(A...){++equips;}};
struct Trade{bool IsTrading(){return false;}};
struct Scene{int GetSceneID(){return 1;}};
struct Achievement{template<class...A>void ActivateHandbook(A...){}};
struct CNpc{struct Data{bool bInteractRune=true;int nRuneGroup=1;}data;Data*GetNpcData(){return &data;}};
struct Role{int cls=clsSorcerer,root=3000,rootReads=0,rootIncs=0,notifications=0;Trade trade;Scene scene;Achievement achievement;
 int GetVIPLevel(){return vlLevel2;}int GetInteractNpc(){return 0;}int CanInteract(CNpc*){return errSuccess;}
 int GetMoveState(){return 0;}Trade*GetTrade(){return &trade;}Scene*GetScene(){return &scene;}
 int GetGuildID(){return 2;}int GetClass(){return cls;}int GetServerGroup(){return 1;}int GetLevel(){return 90;}
 int GetRuneRootCount(int,int cls){rootClass=cls;++rootReads;return root;}void IncRuneRootCount(int,int){++rootIncs;}
 int GetObjID(){return 1;}const char*GetName(){return "test";}template<class...A>void Say(A...){}
 Achievement&GetAchievementList(){return achievement;}void NotifyRole_RuneRootCount(int,int){++notifications;}};
struct CGameWorld{static CGameWorld&GetInstance(){static CGameWorld x;return x;}CNpc*FindNpc(int){return nullptr;}
 const char*GetString(int){return "test";}};
int nextRune=32001,generatedClass=-1,generateCalls=0;
struct CItemMgr{static CItemMgr&GetInstance(){static CItemMgr x;return x;}
 int GenerateRandomRuneData(int,Item*i,int cls,int,int){generatedClass=cls;++generateCalls;
 if(nextRune)i->m_iteminfo.m_wRune[0]=nextRune;return nextRune;}};
template<class T>struct CDataManager{static CDataManager&GetInstance(){static CDataManager x;return x;}
 T*GetData(int id){static T x;x.nClass=rootClass;return id?&x:nullptr;}T*GetFirstData(){static T x;x.nClass=rootClass;return &x;}T*GetNextData(){return nullptr;}};
struct CCliMessageHandler{static CCliMessageHandler&GetInstance(){static CCliMessageHandler x;return x;}
 template<class...A>void DoSendItemChange(A...){}template<class...A>void DoDLChangeItem(A...){}
 template<class...A>void DoSendRuneItem(A...){}template<class...A>void DoDLRuneItem(A...){}template<class...A>void DoWsRuneNodes(A...){} };
struct CItemBag{Role role;Role*m_pOwner=&role;Item weapon;int m_refine_levels[1]={0};int money=50000,stones=2;
 Item*GetItem(int,int){return &weapon;}bool _CheckValidItemPos(int,int){return true;}
 int GetMoney(int){return money;}int GetItemCount(int){return stones;}
 void DeleteItemId(int,int count,int,bool,int){stones-=count;}void SubMoney(int,int cost,int,int){money-=cost;}
 void WsClearRunePending(){}
 INT32 RuneItem(UINT8,UINT8,INT32);};
'''
tests=r'''
int main(){
 const int ids[]={21001,21002,21003,21004,21005,21006,21007};
 const int classes[]={0,1,4,2,3,5,6};
 int count=0;
 for(int i=0;i<7;++i)for(int bound=0;bound<2;++bound){
  int id=ids[i]+10*bound;
  {CItemBag b;b.role.cls=classes[i];b.role.root=0;b.money=bound?0:10000;nextRune=32001;generateCalls=0;
   assert(b.RuneItem(CONSLOT_EQUIPPED,0,id)==errSuccess);
   assert(generateCalls==1&&generatedClass==classes[i]);
   assert(b.stones==1&&b.money==0&&b.weapon.m_iteminfo.m_wRune[0]==32001);
   assert(b.weapon.m_iteminfo.m_dwCostMoney==10123);
   assert(b.role.rootIncs==1);
   assert(b.weapon.unequips==1&&b.weapon.equips==1);++count;}
  {CItemBag b;b.role.cls=classes[i];b.role.root=0;nextRune=0;generateCalls=0;
   assert(b.RuneItem(CONSLOT_EQUIPPED,0,id)==errItemCannotUse);
   assert(b.stones==2&&b.money==50000&&b.weapon.m_iteminfo.m_dwCostMoney==123);
   assert(b.role.rootIncs==0&&b.weapon.unequips==1&&b.weapon.equips==1);++count;}
  if(bound){CItemBag b;b.role.cls=(classes[i]+1)%7;generateCalls=0;
   assert(b.RuneItem(CONSLOT_EQUIPPED,0,id)==errItemUnsatisfied);
   assert(b.stones==2&&generateCalls==0);++count;}
  else{CItemBag b;b.money=9999;b.role.root=0;generateCalls=0;
   assert(b.RuneItem(CONSLOT_EQUIPPED,0,id)==errItemNotEnoughMoneytype02);
   assert(b.money==9999&&b.stones==2&&generateCalls==0);++count;}
 }
 for(int id : {0,21000,21008,21010,21018,21021,99999}){CItemBag b;generateCalls=0;
  assert(b.RuneItem(CONSLOT_EQUIPPED,0,id)==errItemTypeMismatch);
  assert(b.stones==2&&b.money==50000&&generateCalls==0);++count;}
 for(int i=0;i<7;++i){CItemBag b;b.role.cls=classes[i];b.role.root=2499;generateCalls=0;
  assert(b.RuneItem(CONSLOT_EQUIPPED,0,ids[i])==errSuccess);
  assert(generateCalls==0&&b.role.rootIncs==1&&b.stones==1);++count;}
 std::printf("%d production RuneItem transaction scenarios passed\n",count);
}
'''
(OUT/'harness.cpp').write_text(preamble+method+tests,encoding='utf8')
cmd='''@echo off
call "C:\\Program Files\\Microsoft Visual Studio\\2022\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat" >nul
cl /nologo /std:c++20 /EHsc /W3 /I"%s" /Fo"%s\\harness.obj" /Fe"%s\\harness.exe" "%s\\harness.cpp"
if errorlevel 1 exit /b 1
"%s\\harness.exe"
'''%(ROOT/'Server/NewServer/src/gameworld/item',OUT,OUT,OUT,OUT)
(OUT/'run.cmd').write_text(cmd,encoding='utf8')
subprocess.run(['cmd','/c',str(OUT/'run.cmd')],check=True)

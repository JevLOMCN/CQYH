"""Compile the actual production weapon-upgrade methods against owned memory fixtures."""
from pathlib import Path
import re,hashlib,json
ROOT=Path(__file__).resolve().parents[2]
OUT=Path(r'D:/1.05/compat-audit-20261203/weapon-upgrade/native-tests')
OUT.mkdir(parents=True,exist_ok=True)
source=ROOT/'NewServer/src/gameworld/item/item_bag.cpp'
s=source.read_text(encoding='utf-8');body=s[s.index('INT32 CItemBag::WeaponLevelUpPutIn()'):s.index('// Decompose',s.index('INT32 CItemBag::WeaponLevelUpPutIn()'))]
errors=sorted(set(re.findall(r'\berr[A-Za-z0-9_]+',body))-{'errSuccess'})
pre=r"""
#include <array>
#include <map>
#include <vector>
#include <memory>
#include <algorithm>
#include <functional>
#include <iostream>
#include <cstdlib>
#include "ws_weapon_upgrade_policy.h"
using INT32=int;using UINT32=unsigned;using UINT8=unsigned char;using INT16=short;
#define FALSE 0
#define TRUE 1
#define LOG_PROCESS_ERROR(x) do{if(!(x))goto Exit0;}while(0)
#define PROCESS_ERROR(x) LOG_PROCESS_ERROR(x)
#define LOG_PROCESS_ERROR_RET_CODE(x,c) do{if(!(x)){nResult=c;goto Exit0;}}while(0)
#define PROCESS_ERROR_RET_CODE(x,c) LOG_PROCESS_ERROR_RET_CODE(x,c)
#define LOG_CHECK_ERROR(x) do{if(!(x))std::abort();}while(0)
#define _Min(a,b) ((a)<(b)?(a):(b))
int round_div(int a,int b){return (a+b/2)/b;}
unsigned checks;void Check(bool value,const char* what){++checks;if(!value){std::cerr<<what<<"\n";std::exit(1);}}
std::vector<unsigned> rolls;unsigned rollAt;unsigned g_Random(unsigned n){return (rollAt<rolls.size()?rolls[rollAt++]:0)%n;}
void Random(std::initializer_list<unsigned> r){rolls=r;rollAt=0;}
"""
pre+='\nenum {errSuccess=1,'+','.join(errors)+'};\n'
pre+=r"""
enum {CONSLOT_EQUIPPED=0,CONSLOT_DEFAULT=1,CONSLOT_WEAPON_LEVEL_UP=100,NES_MAIN_HAND=0,
ITEMTYPE_EQUIP=10,ITEMTYPE_MATERIAL=11,ITEMSUBTYPE_EQUIP_WEAPON=20,ITEMSUBTYPE_EQUIP_RING=21,ITEMSUBTYPE_EQUIP_NECKLACE=22,ITEMSUBTYPE_EQUIP_BRACELET=23,ITEMSUBTYPE_MATERIAL_WEAPON_LEVELUP=24,
DURTYPE_PURITY=30,IDENTIFY_TYPE_NO=0,IDENTIFY_TYPE_YES=1,IDENTIFY_TYPE_LEVEL_UP=2,CMS_STALL=99,MONEYTYPE_02=2,ITEMLOG_EQUIP_LEVELUP=1,ITEMLOG_EQUIP_LEVELUP_FAILED=2,ITEMLOG_EQUIP_LEVELUP_SUCCEEDED=3,MONEYLOG_EQUIP_LEVELUP=1,MONEYLOG_EQUIP_LEVELUP_TAKE_OUT_IMMEDIATELY=2,EQUIP_DUR_MULTIPLIER=1000,WEAPON_LEVEL_UP_COST=10000,WEAPON_LEVEL_UP_TIME=7200};
struct CRole;
struct ITEM_DATA {int m_byType{},m_bySubType{},m_byDurType{},m_nDur{20};bool m_byLog{};};
struct EQUIP_DATA:ITEM_DATA {int m_nFixAttr[20]{};};
struct ItemInfo {int m_nMaxDur{20000},m_nCurDur{20000},m_byIdentified{1},m_byLevelupTimes{},m_byLuck{},m_byLevelupTypeHidden{},m_byLevelupPointHidden{},m_byLevelupPhyPoint{},m_byLevelupMagPoint{},m_byLevelupTaoPoint{},m_dwCostMoney{},m_byConSlot{},m_byItemSlot{};};
struct Item {EQUIP_DATA* m_pTemplate;ItemInfo m_iteminfo;void SetPos(int c,int s){m_iteminfo.m_byConSlot=c;m_iteminfo.m_byItemSlot=s;}void OnEquip(CRole*,int,int,int){}void OnUnEquip(CRole*,int,int,int){}};
struct NPC_DATA {bool bInteractWeaponLevelUpPutIn{true},bInteractWeaponLevelUpTakeOut{true};};
struct CNpc {NPC_DATA d;NPC_DATA* GetNpcData(){return &d;}};
struct CGameWorld {unsigned now{1000};CNpc npc;bool hasNpc{true};static CGameWorld& GetInstance(){static CGameWorld w;return w;}CNpc* FindNpc(unsigned){return hasNpc?&npc:nullptr;}unsigned GetGameTime(){return now;}};
struct Trade {bool trading{};bool IsTrading(){return trading;}};
struct CRole {Trade trade;bool dead{},free{};int mode{},interact{1};bool IsDead(){return dead;}bool IsFreeMode(){return free;}unsigned GetInteractNpc(){return 1;}int CanInteract(CNpc*){return interact;}int GetMoveState(){return mode;}Trade* GetTrade(){return &trade;}int GetClass(){return 0;}unsigned GetObjID(){return 1;}unsigned GetServerGroup(){return 1;}template<class...T>void ErrorCodeNotify(T...){} };
struct CCliMessageHandler {int submit{},retrieve{},saves{};std::vector<int> results;static CCliMessageHandler& GetInstance(){static CCliMessageHandler m;return m;}void DoSendWeaponLevelUpPutIn(CRole*){++submit;}void DoSendWeaponLevelUpTakeOut(CRole*){++retrieve;}void DoSendWeaponLevelUpResult(CRole*,int r){results.push_back(r);}void DoSaveRole(CRole*,int){++saves;}template<class...T>void DoSyncRoleAvatar(T...){}template<class...T>void DoSendItemChange(T...){}template<class...T>void DoDLChangeItem(T...){} };
struct CItemBag {CRole role;CRole* m_pOwner{&role};std::map<UINT8,Item*> m_cons[2];Item* m_WeaponItem{};unsigned m_dwWeaponLevelUpStartTime{};int m_nWeaponDur{},m_nWeaponPhy{},m_nWeaponMag{},m_nWeaponTao{},m_byMailNotified{},m_refine_levels[13]{};int gold{200000};bool failSub{},failRemove{},full{},failAdd{};
 Item* GetItem(int c,int slot){auto i=m_cons[c].find(static_cast<UINT8>(slot));return i==m_cons[c].end()?nullptr:i->second;}
 int GetMoney(int){return gold;}int SubMoney(int,int amount,int,int){if(failSub||gold<amount)return errItemNotEnoughMoneytype02;gold-=amount;return errSuccess;}int AddMoney(int,int amount,int,int){gold+=amount;return errSuccess;}
 int RemoveItem(int c,int slot,int){if(failRemove)return errItemNotFound;m_cons[c].erase(static_cast<UINT8>(slot));return errSuccess;}
 int DeleteItemPos(int c,int slot,int,int,int){return m_cons[c].erase(static_cast<UINT8>(slot))?errSuccess:errItemNotFound;}
 int AddItem(Item* item,int,int){if(failAdd||full)return errItemBagFull;int i=0;while(m_cons[1].count(static_cast<UINT8>(i)))++i;m_cons[1][static_cast<UINT8>(i)]=item;item->SetPos(1,i);return errSuccess;}
 unsigned GetFreeSlots(int){return full?0:50-unsigned(m_cons[1].size());}void CheckWeight(){}
 int WeaponLevelUpPutIn();int WeaponLevelUpPutInSelected(const UINT8[6],const UINT8[6]);int _WeaponLevelUpPutIn(const UINT8*,const UINT8*);int WeaponLevelUpTakeOut();int WeaponLevelUpTakeOutImmediately();void OnPhyAttack();
};
"""
test=r"""
struct Fixture {CItemBag b;EQUIP_DATA weapon,ore,jewel,other;Item w{&weapon},o{&ore},j{&jewel},extraOre{&ore},extraJewel{&jewel},irrelevant{&other};std::array<UINT8,6> js,os;
 Fixture(){CGameWorld::GetInstance().now=1000;CGameWorld::GetInstance().hasNpc=true;weapon.m_byType=ITEMTYPE_EQUIP;weapon.m_bySubType=ITEMSUBTYPE_EQUIP_WEAPON;ore.m_byType=ITEMTYPE_MATERIAL;ore.m_bySubType=ITEMSUBTYPE_MATERIAL_WEAPON_LEVELUP;ore.m_byDurType=DURTYPE_PURITY;jewel.m_byType=ITEMTYPE_EQUIP;jewel.m_bySubType=ITEMSUBTYPE_EQUIP_RING;jewel.m_nFixAttr[0]=10;other.m_byType=ITEMTYPE_EQUIP;other.m_bySubType=999;o.m_iteminfo.m_nCurDur=20;extraOre.m_iteminfo.m_nCurDur=20;b.m_cons[0][0]=&w;b.m_cons[1]={{3,&o},{4,&j},{8,&extraOre},{9,&extraJewel},{10,&irrelevant}};js.fill(255);os.fill(255);js[0]=4;os[0]=3;}
 int Put(){return b.WeaponLevelUpPutInSelected(js.data(),os.data());}
 void Unchanged(){Check(b.gold==200000&&!b.m_WeaponItem&&b.GetItem(0,0)==&w&&b.m_cons[1].size()==5,"rejected request mutated inventory or wallet");}
};
int main(){
 for(int type=1;type<=3;++type){Fixture f;f.w.m_iteminfo.m_byIdentified=2;f.w.m_iteminfo.m_byLevelupTypeHidden=type;f.w.m_iteminfo.m_byLevelupPointHidden=3;auto* original=&f.w;f.b.OnPhyAttack();Check(f.b.GetItem(0,0)==original,"successful trial lost original weapon");Check(f.w.m_iteminfo.m_byLevelupPhyPoint+f.w.m_iteminfo.m_byLevelupMagPoint+f.w.m_iteminfo.m_byLevelupTaoPoint==1,"reference success must add exactly one point");Check(f.w.m_iteminfo.m_byIdentified==1&&f.w.m_iteminfo.m_byLevelupTypeHidden==0&&f.w.m_iteminfo.m_byLevelupPointHidden==0,"success left pending hidden state");}

 {Fixture f;Check(f.Put()==errSuccess,"put selected");Check(f.b.gold==190000&&f.b.m_WeaponItem==&f.w&&!f.b.GetItem(0,0),"weapon escrow and fee");Check(!f.b.GetItem(1,3)&&!f.b.GetItem(1,4)&&f.b.GetItem(1,8)==&f.extraOre&&f.b.GetItem(1,9)==&f.extraJewel&&f.b.GetItem(1,10)==&f.irrelevant,"unselected materials consumed");Check(f.Put()!=errSuccess,"duplicate submit");
  Check(f.b.WeaponLevelUpTakeOut()==errSuccess&&f.b.m_WeaponItem==&f.w,"wait must retain escrow");
  CGameWorld::GetInstance().now+=7200;f.b.full=true;Check(f.b.WeaponLevelUpTakeOut()!=errSuccess&&f.b.m_WeaponItem==&f.w,"full bag lost escrow");f.b.full=false;Random({0,0,1,1});Check(f.b.WeaponLevelUpTakeOut()==errSuccess&&!f.b.m_WeaponItem,"normal retrieve after timer");Check(f.w.m_iteminfo.m_byIdentified==2&&f.w.m_iteminfo.m_byLevelupPhyPoint==0,"result applied before trial");Check(f.b.WeaponLevelUpTakeOut()!=errSuccess,"duplicate retrieve");int bagSlot=f.w.m_iteminfo.m_byItemSlot;f.b.m_cons[1].erase(static_cast<UINT8>(bagSlot));f.b.m_cons[0][0]=&f.w;f.b.OnPhyAttack();Check(f.w.m_iteminfo.m_byIdentified==1&&f.w.m_iteminfo.m_byLevelupPhyPoint==1&&CCliMessageHandler::GetInstance().results.back()==1,"successful trial");f.b.OnPhyAttack();Check(f.w.m_iteminfo.m_byLevelupPhyPoint==1,"trial applied twice");}
 {Fixture f;Check(f.Put()==errSuccess,"fast put");Random({0,129});Check(f.b.WeaponLevelUpTakeOutImmediately()==errSuccess&&f.b.gold==90000,"quick fee");f.b.m_cons[1].erase(static_cast<UINT8>(f.w.m_iteminfo.m_byItemSlot));f.b.m_cons[0][0]=&f.w;f.b.OnPhyAttack();Check(!f.b.GetItem(0,0)&&CCliMessageHandler::GetInstance().results.back()==0,"failed trial must break weapon once");}
 for(int which=0;which<12;++which){Fixture f;switch(which){case 0:f.os[1]=3;break;case 1:f.js[0]=3;break;case 2:f.os[0]=10;break;case 3:f.os[0]=254;break;case 4:f.os.fill(255);break;case 5:f.b.gold=9999;break;case 6:f.w.m_iteminfo.m_byIdentified=2;break;case 7:f.w.m_iteminfo.m_byLevelupPhyPoint=7;break;case 8:f.b.role.trade.trading=true;break;case 9:f.b.failSub=true;break;case 10:f.b.failRemove=true;break;case 11:f.o.m_iteminfo.m_nCurDur=0;break;}int before=f.b.gold;Check(f.Put()!=errSuccess,"bad request accepted");Check(f.b.gold==before,"failed transaction changed money");f.b.gold=200000;f.Unchanged();}
 {Fixture f;f.js.fill(255);Check(f.Put()==errSuccess&&f.b.GetItem(1,4)==&f.j,"empty optional jewelry must not consume other jewelry");}
 {Fixture f;Check(f.b.WeaponLevelUpPutIn()==errSuccess&&f.b.GetItem(1,10)==&f.irrelevant,"legacy path hangs on unrelated equipment");}
 {Fixture f;Check(f.Put()==errSuccess,"failed-add preparation");f.b.failAdd=true;Random({0,0,1,1});int before=f.b.gold;Check(f.b.WeaponLevelUpTakeOutImmediately()!=errSuccess&&f.b.gold==before&&f.b.m_WeaponItem==&f.w&&f.w.m_iteminfo.m_byIdentified==1,"failed delivery failed to restore escrow/fee");}
 {Fixture f;f.w.m_iteminfo.m_byLevelupPhyPoint=6;f.w.m_iteminfo.m_byIdentified=2;f.w.m_iteminfo.m_byLevelupTypeHidden=1;f.w.m_iteminfo.m_byLevelupPointHidden=3;f.b.OnPhyAttack();Check(f.w.m_iteminfo.m_byLevelupPhyPoint==7,"upgrade exceeded seven-point cap");}
 for(unsigned r=0;r<60;++r){Check(cqyh::weapon_upgrade::Attribute(1,2,10,r)==3,"Tao maximum selection");Check(cqyh::weapon_upgrade::Attribute(10,2,1,r)==1,"physical maximum");Check(cqyh::weapon_upgrade::Attribute(1,10,2,r)==2,"magic maximum");}
 int ties[3]{};for(unsigned r=0;r<6;++r)++ties[cqyh::weapon_upgrade::Attribute(5,5,5,r)-1];Check(ties[0]==2&&ties[1]==2&&ties[2]==2,"tie bias");
 std::cout<<checks<<" native workflow checks passed\n";
}
"""
(OUT/'production_methods_test.cpp').write_text(pre+body+test,encoding='utf-8')
(OUT/'production-source.json').write_text(json.dumps({'source':str(source),'sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'scope':'actual extracted PutIn/TakeOut/TakeOutImmediately/OnPhyAttack; owned in-memory fixtures, no WS or player data'},indent=2),encoding='utf-8')
(OUT/'run.cmd').write_text('@echo off\ncall "C:\\Program Files\\Microsoft Visual Studio\\2022\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat" -vcvars_ver=14.43 >nul\ncd /d "'+str(OUT)+'"\ncl /nologo /std:c++20 /EHsc /I"'+str(ROOT/'NewServer/inc/gameworld')+'" production_methods_test.cpp /Fe:production_methods_test.exe\nif errorlevel 1 exit /b 1\nproduction_methods_test.exe\nexit /b %errorlevel%\n',encoding='utf-8')

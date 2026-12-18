from pathlib import Path
import re
r=Path(__file__).resolve().parents[3];c=Path(r'D:/1.05/compat-audit-20261203/wargear');n=c/'native';b=Path(r'D:/1.05/compat-audit-20261203/bicheng/native')
lines=(n/'members.txt').read_text(encoding='utf-8-sig').splitlines();names=['item_bag','role','spell_bullet','load_role_v_1','load_role_v_3'];members=[]
for name in names:
 found=[s for s in lines if s.lower().endswith('\\'+name+'.obj') or s.lower().endswith('/'+name+'.obj')];assert len(found)==1,(name,found);members+=found
(n/'strip.rsp').write_text(f'/nologo /OUT:"{n}/stripped.lib" "{b}/gameworld-bicheng.lib" '+ ' '.join('/REMOVE:"'+m+'"' for m in members),encoding='utf-16')
(n/'archive.rsp').write_text(f'/nologo /OUT:"{n}/gameworld-wargear.lib" "{n}/stripped.lib" '+' '.join(f'"{n/name}.obj"' for name in names),encoding='utf-16')
s=(b/'gameserver-link.rsp').read_text(encoding='utf-16').replace(str(b/'gameworld-bicheng.lib'),str(n/'gameworld-wargear.lib'))
for ext in ['exe','pdb','lib']:s=s.replace(str(b/('gameserver64.'+ext)),str(n/('gameserver64.'+ext)))
(n/'gameserver-link.rsp').write_text(s,encoding='utf-16')
(n/'link.cmd').write_text(f'''@echo off
call "C:\\Program Files\\Microsoft Visual Studio\\2022\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat" -vcvars_ver=14.43 >nul
lib @"{n}/strip.rsp"
if errorlevel 1 exit /b 1
lib @"{n}/archive.rsp"
if errorlevel 1 exit /b 1
cd /d "{r}/Server/build/release-publish-20261201-v2/NewServer/src/gameserver"
link @"{n}/gameserver-link.rsp"
exit /b %errorlevel%
''',encoding='utf-8')
# Real production method fixture.
s=(r/'Server/NewServer/src/gameworld/item/item_bag.cpp').read_text(encoding='utf-8');methods=s[s.index('Item* CItemBag::GetWargear()'):s.index('INT32 CItemBag::AddDestinyWeapon(')]
start=s.index('    // OnSecond invokes this once per second.');end=s.index('    // Check whether a weapon upgrade is in progress',start);tick=s[start:end]
start=s.index('    // Recovery stones and offhand equipment share one wargear slot.');end=s.index('    // Check: source is storage 2',start);move=s[start:end]
pre=r'''
#include <map>
#include <algorithm>
#include <iostream>
#include <cassert>
#include "ws_wargear_policy.h"
using INT32=int;using BOOL=bool;
#define FALSE false
#define TRUE true
#define LOG_CHECK_ERROR(x) assert(x)
enum{errSuccess=1,errItemUnknown,errItemTypeMismatch,errItemUnsatisfied,ITEMTYPE_EQUIP,ITEMTYPE_RECOVER,ITEMTYPE_USABLE,ITEMSUBTYPE_EQUIP_OFFHAND,ITEMSUBTYPE_RECOVER_HP,ITEMSUBTYPE_RECOVER_MP,ITEMSUBTYPE_RECOVER_HPMP,ITEMSUBTYPE_USABLE_QUIVER,ITEMSUBTYPE_USABLE_RUNE,ITEMSUBTYPE_USABLE_GREY_POWDER,ITEMSUBTYPE_USABLE_YELLOW_POWDER,ITEMLOG_RECOVER_USED_UP,catMaxHp,catMaxMp, BINDTYPE_BOE=90,BINDTYPE_BINDED=91};
enum{CONSLOT_DEFAULT=1,CONSLOT_RECOVER=6,NES_WARGEAR=15,MONEYTYPE_COUNT=20};
struct ITEM_DATA{int m_nTemplateID{},m_byType{ITEMTYPE_EQUIP},m_bySubType{ITEMSUBTYPE_EQUIP_OFFHAND},level{25};};
struct ItemInfo{int m_nCurDur{1000},m_byBindType{},m_byConSlot{1},m_byItemSlot{3};};
struct Role{int cls{},level{50},hp{50},mp{50},maxhp{100},maxmp{100};int GetClass(){return cls;}int GetAttr(int id){return id==catMaxHp?maxhp:maxmp;}int GetHp(){return hp;}int GetMp(){return mp;}void ChangeHp(int v,int){hp+=v;}void ChangeMp(int v){mp+=v;}};
struct Item{ITEM_DATA data;ITEM_DATA*m_pTemplate{&data};ItemInfo m_iteminfo;int equipped{},unequipped{};void OnEquip(Role*,int refine,int,int slot){assert(refine==0&&slot==15);++equipped;}void OnUnEquip(Role*,int refine,int,int slot){assert(refine==0&&slot==15);++unequipped;}};
template<class T>struct CDataManager{std::map<int,ITEM_DATA> data;static CDataManager&GetInstance(){static CDataManager v;return v;}const ITEM_DATA*GetData(int id){auto i=data.find(id);return i==data.end()?nullptr:&i->second;}};
struct CCliMessageHandler{int changes{},syncs{};static CCliMessageHandler&GetInstance(){static CCliMessageHandler v;return v;}void DoSendItemChange(Role*,Item*){++changes;}void DoSyncRoleEquipData(Role*,Role*,int crc){assert(crc==0);++syncs;}};
struct CItemBag{Role role;Role*m_pOwner{&role};std::map<int,Item*> cells[7];bool failMove{};int deleted{};
 Item*GetItem(int con,int slot){auto i=cells[con].find(slot);return i==cells[con].end()?nullptr:i->second;}
 bool _Satisfied(Role*r,Item*i){return r->level>=i->data.level;}
 int _MoveItem(int a,int x,int b,int y){if(failMove)return errItemUnknown;auto*src=GetItem(a,x);auto*dst=GetItem(b,y);cells[a].erase(x);cells[b].erase(y);cells[b][y]=src;src->m_iteminfo.m_byConSlot=b;src->m_iteminfo.m_byItemSlot=y;if(dst){cells[a][x]=dst;dst->m_iteminfo.m_byConSlot=a;dst->m_iteminfo.m_byItemSlot=x;}return errSuccess;}
 void DeleteItemPos(int con,int slot,int,int,int){++deleted;cells[con].erase(slot);}
 Item*GetWargear();void ConsumeWargearDur(int);BOOL CanReplaceSpellItem(int,int,int,int);int WargearHitBonus();int WargearFlatDamage();void WargearHitRecovery();void Tick();int Move(int,int,int,int);
};
'''
code=pre+methods+'\nvoid CItemBag::Tick(){'+tick+'}\nint CItemBag::Move(int srcconslot,int srcitemslot,int dstconslot,int dstitemslot){int nResult=errItemUnknown;auto*srcitem=GetItem(srcconslot,srcitemslot);auto*dstitem=GetItem(dstconslot,dstitemslot);'+move+'return nResult;}\n'
code+=r'''
int main(){int checks=0;const int classes[]={0,0,1,1,2,2,3,3,4,4,5,5,0,1,2,3,4,5,0};
 for(int id=99999100;id<=99999118;++id)for(int cls=0;cls<7;++cls){CItemBag b;Item item;item.data.m_nTemplateID=id;item.m_iteminfo.m_byBindType=BINDTYPE_BOE;b.role.cls=cls;b.cells[1][3]=&item;const bool valid=id==99999118||cls==classes[id-99999100];const int before=CCliMessageHandler::GetInstance().syncs;int result=b.Move(1,3,6,0);assert((result==errSuccess)==valid);++checks;
 if(valid){assert(b.GetItem(6,0)==&item&&item.equipped==1&&item.m_iteminfo.m_byBindType==BINDTYPE_BINDED&&CCliMessageHandler::GetInstance().syncs==before+1);assert(b.Move(6,0,1,3)==errSuccess&&item.unequipped==1&&b.GetWargear()==nullptr);checks+=2;}else {assert(b.GetItem(1,3)==&item&&!b.GetItem(6,0)&&item.equipped==0);++checks;}}
 for(int id=99999100;id<=99999118;++id){CItemBag b;Item item;item.data.m_nTemplateID=id;b.role.cls=classes[id-99999100];b.cells[6][0]=&item;auto e=cqyh::wargear::Data(id);b.Tick();assert(b.role.hp==50+e.hp&&b.role.mp==50+e.mp&&item.m_iteminfo.m_nCurDur==1000-e.hp-e.mp);++checks;
 b.role.hp=b.role.maxhp;b.role.mp=b.role.maxmp;const int old=item.m_iteminfo.m_nCurDur;b.Tick();assert(item.m_iteminfo.m_nCurDur==old);++checks;}
 for(int hp=0;hp<30;++hp)for(int mp=0;mp<30;++mp)for(int dur=0;dur<40;++dur){int a=cqyh::wargear::Recovery(15,hp,dur);int b=cqyh::wargear::Recovery(21,mp,dur-a);assert(a>=0&&a<=hp&&b>=0&&b<=mp&&a+b<=dur);++checks;}
 {CItemBag b;Item item;item.data.m_nTemplateID=99999112;b.cells[6][0]=&item;item.m_iteminfo.m_nCurDur=1;b.Tick();assert(b.role.hp==51&&b.role.mp==50&&item.m_iteminfo.m_nCurDur==0&&item.unequipped==1&&!b.deleted);b.Tick();assert(b.role.hp==51);checks+=2;}
 {CItemBag b;Item item;item.data.m_nTemplateID=421;item.data.m_byType=ITEMTYPE_RECOVER;item.data.m_bySubType=ITEMSUBTYPE_RECOVER_HPMP;item.data.level=1;b.cells[6][0]=&item;item.m_iteminfo.m_nCurDur=1;b.Tick();assert(b.role.hp==51&&b.role.mp==50&&b.deleted==1&&!b.GetWargear());++checks;}
 {CItemBag b;Item item;item.data.m_nTemplateID=99999106;b.role.cls=3;b.cells[6][0]=&item;b.WargearHitRecovery();assert(b.role.hp==60&&item.m_iteminfo.m_nCurDur==999);b.role.hp=100;b.WargearHitRecovery();assert(item.m_iteminfo.m_nCurDur==999);checks+=2;}
 for(int id=99999100;id<=99999118;++id){CItemBag b;Item item;item.data.m_nTemplateID=id;b.role.cls=classes[id-99999100];b.cells[6][0]=&item;auto e=cqyh::wargear::Data(id);assert(b.WargearHitBonus()==e.hitBonus&&b.WargearFlatDamage()==e.flat);++checks;
 for(int sub:{ITEMSUBTYPE_USABLE_QUIVER,ITEMSUBTYPE_USABLE_RUNE,ITEMSUBTYPE_USABLE_GREY_POWDER,ITEMSUBTYPE_USABLE_YELLOW_POWDER}){bool expected=sub==ITEMSUBTYPE_USABLE_QUIVER?e.arrow:e.tao;assert(bool(b.CanReplaceSpellItem(0,ITEMTYPE_USABLE,sub,1))==expected);++checks;}
 assert(!b.CanReplaceSpellItem(3,0,0,1)&&!b.CanReplaceSpellItem(0,ITEMTYPE_EQUIP,ITEMSUBTYPE_USABLE_RUNE,1));++checks;
 item.m_iteminfo.m_nCurDur=0;assert(!b.CanReplaceSpellItem(0,ITEMTYPE_USABLE,ITEMSUBTYPE_USABLE_QUIVER,1)&&!b.WargearHitBonus()&&!b.WargearFlatDamage());++checks;}
 std::cout<<checks<<" actual wargear methods and recovery budget checks passed\n";
}
'''
(n/'native-test.cpp').write_text(code,encoding='utf-8');(n/'native-test.cmd').write_text(f'''@echo off
call "C:\\Program Files\\Microsoft Visual Studio\\2022\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat" -vcvars_ver=14.43 >nul
cd /d "{n}"
cl /nologo /std:c++20 /EHsc /I"{r}/Server/NewServer/inc/gameworld" native-test.cpp /Fe:native-test.exe
if errorlevel 1 exit /b 1
native-test.exe
exit /b %errorlevel%
''',encoding='utf-8')

print('Owned-memory wargear tests generated; no deployment or networking')

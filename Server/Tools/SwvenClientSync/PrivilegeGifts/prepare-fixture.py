from pathlib import Path
r=Path(r'D:\1.05\compat-audit-20261211\privilege-align');src=Path(r'D:\1.05\1.05CQYH\CQYH\Server\NewServer\src\gameworld\item\item_bag.cpp').read_text('utf8');a=src.index('    const int giftId=');b=src.index('    if(giftId==1500898)',a);body=src[a:b]
prefix=r'''#include <vector>
#include <map>
#include <utility>
#include <cstdio>
#include <stdexcept>
using UINT8=unsigned char;constexpr int CONSLOT_DEFAULT=0,ITEMLOG_PACKAGE=1,BINDTYPE_BINDED=1,errSuccess=0,errItemCannotUse=1,errItemBagFull=2,errItemUnknown=3;
struct Template{int m_nTemplateID;};struct Item{Template data;Template* m_pTemplate=&data;struct{int m_byBindType=0;}m_iteminfo;int amount;Item(int id,int count):data{id},amount(count){}};
int roll=0;int g_Random(int max){return roll%max;}
struct CItemMgr{int allocateFail=-1,allocated=0,live=0;static CItemMgr& GetInstance(){static CItemMgr m;return m;}Item* GenerateItem(int id,int count){if(allocated++==allocateFail)return nullptr;++live;return new Item(id,count);}void DestroyItem(Item* p){--live;delete p;}};
struct Owner{int cls;int GetClass(){return cls;}};
struct Bag{Owner owner;Owner* m_pOwner=&owner;int m_con_sizes[1]={64};std::map<int,Item*> items;int failInsert=-1,attempt=0,consumed=0;~Bag(){for(auto& p:items)CItemMgr::GetInstance().DestroyItem(p.second);}Item* GetItem(int,UINT8 pos){auto i=items.find(pos);return i==items.end()?nullptr:i->second;}int AddItemToDefaultCon(Item* p,int,UINT8 pos,int){if(attempt++==failInsert)return 99;items[pos]=p;return 0;}int DeleteItemPos(int,UINT8 pos,int count,int,int){auto* p=items.at(pos);if(p->amount!=count)throw std::runtime_error("rollback amount");CItemMgr::GetInstance().DestroyItem(p);items.erase(pos);return 0;}void _OnUseItemSuccess(int,int,Item*){++consumed;}int Use(Item* item){int conslot=0,itemslot=0;
'''
post=r'''return -10;}};
int main(){int checks=0;auto C=[&](bool x){++checks;if(!x)throw std::runtime_error("assert");};
for(int id:{1500893,1500894,1500895,1500896,1500897})for(int cls=0;cls<7;++cls)for(int choice=0;choice<2;++choice){auto& mgr=CItemMgr::GetInstance();mgr={};roll=choice;{Bag b;b.owner.cls=cls;Item gift(id,1);C(b.Use(&gift)==0);C(b.consumed==1);C(!b.items.empty());int meditation=0,runes=0;for(auto& p:b.items){C(p.second->m_iteminfo.m_byBindType==1);if(p.second->data.m_nTemplateID==91184)meditation+=p.second->amount;if(p.second->data.m_nTemplateID>=21001&&p.second->data.m_nTemplateID<=21007)runes+=p.second->amount;}C(meditation==(id==1500897?0:2));if(id==1500894)C(runes==100);}C(mgr.live==0);}
for(int id:{1500893,1500894,1500895,1500896,1500897})for(int fail=0;fail<9;++fail)for(bool allocation:{false,true}){auto& mgr=CItemMgr::GetInstance();mgr={};roll=1;{Bag b;b.owner.cls=6;if(allocation)mgr.allocateFail=fail;else b.failInsert=fail;Item gift(id,1);int status=b.Use(&gift);if(status){C(b.items.empty());C(b.consumed==0);C(mgr.live==0);}else C(b.consumed==1);}C(mgr.live==0);}
{Bag b;b.m_con_sizes[0]=0;Item gift(1500893,1);C(b.Use(&gift)==errItemBagFull);C(b.consumed==0);}
printf("PASS %d actual production gift block: seven classes, quantities, rolls, slot denial, allocation/delivery failure rollback\n",checks);}
'''
(r/'gift-fixture.cpp').write_text(prefix+body+post,encoding='utf8')
cmd='@echo off\ncall "C:\\Program Files\\Microsoft Visual Studio\\2022\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat" -vcvars_ver=14.43 >nul\ncl /nologo /std:c++20 /EHsc /O2 /Fo"'+str(r/'gift-fixture.obj')+'" /Fe"'+str(r/'gift-fixture.exe')+'" "'+str(r/'gift-fixture.cpp')+'"\nif errorlevel 1 exit /b 1\n"'+str(r/'gift-fixture.exe')+'"\n';(r/'gift-fixture.cmd').write_text(cmd,encoding='ascii')
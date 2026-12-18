#include <vector>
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
    const int giftId=item->m_pTemplate->m_nTemplateID;
    if(giftId==1500893||giftId==1500894||giftId==1500895||giftId==1500896||giftId==1500897){
        std::vector<std::pair<int,int>> specs;
        if(giftId==1500893){for(int i=0;i<8;++i)specs.emplace_back(383,1);specs.emplace_back(91184,2);}
        if(giftId==1500894){static const int stones[]={21001,21002,21004,21005,21003,21006,21007};const int cls=m_pOwner->GetClass();if(cls<0||cls>=7)return errItemCannotUse;specs.emplace_back(stones[cls],100);specs.emplace_back(91184,2);}
        if(giftId==1500895){for(int id:{80201,80202,80206})specs.emplace_back(id,1);specs.emplace_back(91184,2);}
        if(giftId==1500896){static const int pool[]={10820,10320,10110,10620,10720};for(int n=1+g_Random(2);n>0;--n)specs.emplace_back(pool[g_Random(5)],1);specs.emplace_back(91184,2);}
        if(giftId==1500897){static const int pool[]={99920017,99920018,99920019,99920045,99930019,99930020,99930021,99930049,99940010,99940012,99940016,99940021,99940038,99920074,99920084,99920204,99930075,99930085,99930095,99940073,99940083,99940093};specs.emplace_back(pool[g_Random(sizeof(pool)/sizeof(pool[0]))],1);}
        std::vector<UINT8> slots;for(int pos=0;pos<m_con_sizes[CONSLOT_DEFAULT]&&slots.size()<specs.size();++pos)if(!GetItem(CONSLOT_DEFAULT,static_cast<UINT8>(pos)))slots.push_back(static_cast<UINT8>(pos));
        if(slots.size()!=specs.size())return errItemBagFull;
        std::vector<Item*> outputs;for(const auto& spec:specs){Item* p=CItemMgr::GetInstance().GenerateItem(spec.first,spec.second);if(!p){for(auto* v:outputs)CItemMgr::GetInstance().DestroyItem(v);return errItemUnknown;}p->m_iteminfo.m_byBindType=BINDTYPE_BINDED;outputs.push_back(p);}
        for(size_t i=0;i<outputs.size();++i){int result=AddItemToDefaultCon(outputs[i],CONSLOT_DEFAULT,slots[i],ITEMLOG_PACKAGE);if(result!=errSuccess){for(size_t j=0;j<i;++j)DeleteItemPos(CONSLOT_DEFAULT,slots[j],specs[j].second,ITEMLOG_PACKAGE,giftId);for(size_t j=i;j<outputs.size();++j)CItemMgr::GetInstance().DestroyItem(outputs[j]);return result;}}
        _OnUseItemSuccess(conslot,itemslot,item);return errSuccess;
    }
return -10;}};
int main(){int checks=0;auto C=[&](bool x){++checks;if(!x)throw std::runtime_error("assert");};
for(int id:{1500893,1500894,1500895,1500896,1500897})for(int cls=0;cls<7;++cls)for(int choice=0;choice<2;++choice){auto& mgr=CItemMgr::GetInstance();mgr={};roll=choice;{Bag b;b.owner.cls=cls;Item gift(id,1);C(b.Use(&gift)==0);C(b.consumed==1);C(!b.items.empty());int meditation=0,runes=0;for(auto& p:b.items){C(p.second->m_iteminfo.m_byBindType==1);if(p.second->data.m_nTemplateID==91184)meditation+=p.second->amount;if(p.second->data.m_nTemplateID>=21001&&p.second->data.m_nTemplateID<=21007)runes+=p.second->amount;}C(meditation==(id==1500897?0:2));if(id==1500894)C(runes==100);}C(mgr.live==0);}
for(int id:{1500893,1500894,1500895,1500896,1500897})for(int fail=0;fail<9;++fail)for(bool allocation:{false,true}){auto& mgr=CItemMgr::GetInstance();mgr={};roll=1;{Bag b;b.owner.cls=6;if(allocation)mgr.allocateFail=fail;else b.failInsert=fail;Item gift(id,1);int status=b.Use(&gift);if(status){C(b.items.empty());C(b.consumed==0);C(mgr.live==0);}else C(b.consumed==1);}C(mgr.live==0);}
{Bag b;b.m_con_sizes[0]=0;Item gift(1500893,1);C(b.Use(&gift)==errItemBagFull);C(b.consumed==0);}
printf("PASS %d actual production gift block: seven classes, quantities, rolls, slot denial, allocation/delivery failure rollback\n",checks);}

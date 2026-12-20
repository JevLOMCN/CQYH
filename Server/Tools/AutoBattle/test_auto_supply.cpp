// Compile with the gameworld include and object source directories on the include path.
// The real policy and shop/loot callbacks are exercised with an in-memory bag.
#include <array>
#include <map>
#include <vector>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include "ws_auto_supply.h"
#define INF(...) ((void)0)
#define CONVERT_TIME(ms) ((ms)*16/1000)
enum {clsWarrior,clsMage,clsRogue,clsArcher,clsTaoist,clsSpear,clsSorcerer};
enum {errSuccess=1,CONSLOT_DEFAULT=1,CONSLOT_RESOURCE=2,CONSLOT_RECOVER=3,
      MAX_DECOMPOSE_ITEM_COUNT=3, ITEMTYPE_EQUIP=1, ITEMSUBTYPE_EQUIP_OFFHAND=4,
      MONEYTYPE_INVALID=0,MONEYTYPE_02=2,TRUE=1,rsPlaying=4,essNotOpen=0,IDENTIFY_TYPE_YES=1};
namespace cqyh::privilege {constexpr int kSupremeType=7;}
struct CGameWorld{
    unsigned frame=100;
    unsigned GetGameFrame()const{return frame;}
    static CGameWorld& GetInstance(){static CGameWorld w;return w;}
    int GetGameTime(){return 100;}
};
struct Template{
    int m_nTemplateID=0,m_byRequireLevel=25,m_byType=1,m_bySubType=4,m_byRequireClass=127,m_nCanDecompose=1;
};
struct Row{
    Template* m_pItemTemplate{};
    int m_nItemID=0,m_nItemCount=1,m_nCostItemID1=2,m_nCostValue1=500000,m_nCostItemID2=0;
    int m_nIndex=0;
};
struct CNpcShopMgr{
    Template data[16]{};
    Row rows[16]{};
    CNpcShopMgr(){
        for(int i=1;i<=7;++i)setup(i,i==7?99999119:99999100+2*(i-1),500000);
        setup(8,303,560);
        setup(14,352,2500);
        setup(15,382,15000);
        setup(16,40001,2000);
        data[14].m_byRequireLevel=1;
    }
    void setup(int tableIndex,int id,int fee){
        // CNpcShopMgr::Init appends rows in table order, without a dummy first row.
        int i=tableIndex-1;
        data[i].m_nTemplateID=id;
        rows[i]={&data[i],id,1,2,fee,0,tableIndex};
    }
    static CNpcShopMgr& GetInstance(){static CNpcShopMgr shop;return shop;}
    Row* FindShopData(int shop,int i){assert(shop==107 && i>=0 && i<16);return &rows[i];}
};
struct Info{
    int m_nTemplateID=0,m_nCurDur=1,m_byItemSlot=0,m_Exclusive=0,m_dwRoleID=0,m_dwCostMoney=0,
        m_byLuck=0,m_byLevelupTimes=0,m_byLevelupPhyPoint=0,m_byLevelupMagPoint=0,m_byLevelupTaoPoint=0,
        m_byLevelupTypeHidden=0,m_byLevelupPointHidden=0,m_dwSocketCombination=0,m_byIdentified=1;
    unsigned long long m_llGuid=100;
    int m_wRune[2]{},m_nSoulID[3]{},attrs[5]{};
    int GetRandomAttribute(int slot)const{return attrs[slot];}
};
struct Item{Info m_iteminfo;Template* m_pTemplate;};
struct Bag{
    long long gold=515000;
    int equipped=0,frees=24,decomposed=-1,idx=0;
    bool jammed=false,denySalvage=false;
    std::vector<Item> inventory[4];
    void Begin(int){idx=0;}
    const Item* Next(int c){return idx<int(inventory[c].size())?&inventory[c][idx++]:nullptr;}
    int GetItemCount(int id){for(int c:{1,2})for(auto& x:inventory[c])if(x.m_iteminfo.m_nTemplateID==id)return 1;return 0;}
    Item* GetItem(int c,int pos){
        if(c==3)return equipped?&dummy:nullptr;
        return pos<int(inventory[c].size())?&inventory[c][pos]:nullptr;
    }
    Item dummy{};
    long long GetMoney(int currency,int only){assert(currency==2&&only);return gold;}
    int GetFreeSlots(int){return frees;}
    int MoveItem(int c,int pos,int to,int dest){
        assert(!equipped && to==3 && dest==0);
        if(jammed)return 0;
        equipped=GetItem(c,pos)->m_iteminfo.m_nTemplateID;
        inventory[c].erase(inventory[c].begin()+pos);return 1;
    }
    void add(int c,int id,Template* t=nullptr){
        Info info;info.m_nTemplateID=id;info.m_byItemSlot=int(inventory[c].size());
        static Template fallback;inventory[c].push_back({info,t?t:&fallback});
    }
    int Decompose(int c,int slot){
        if(denySalvage)return 0;
        assert(c==1 && decomposed<0);decomposed=slot;
        inventory[c].erase(inventory[c].begin()+slot);return 1;
    }
};
class CRole{
public:
    Bag bag;
    bool expired=false,blocked=false,trading=false;
    int var[256]{},cls=clsWarrior,level=55,calls=0;
    int GetClientVariable(int i){return var[i];}
    int GetClass(){return cls;}
    int GetLevel(){return level;}
    int GetObjID(){return 1;}
    int scene=5,session=12;
    int GetSessionID(){return session;}
    int GetScene(){return scene;}
    Bag* GetItemBag(){return &bag;}
    CRole& GetWsPrivilege(){return *this;}
    CRole& State(){return *this;}
    int Current()const{return 7;}
    bool Active(int)const{return !expired;}
    CRole* GetTrade(){return this;}
    CRole* GetStall(){return this;}
    int GetState(){return rsPlaying;}
    bool IsLoading(){return false;}
    bool IsDead(){return false;}
    bool IsFreeMode(){return false;}
    bool IsTrading(){return trading;}
    int GetStallState(){return 0;}
    int BuyItem(int shop,int index,int count){
        ++calls;assert(count==1);
        if(blocked||!bag.frees)return 0;
        auto* row=CNpcShopMgr::GetInstance().FindShopData(shop,index);
        assert(bag.gold>=row->m_nCostValue1);
        bag.gold-=row->m_nCostValue1;
        bag.add(1,row->m_nItemID,row->m_pItemTemplate);return 1;
    }
};
struct Battle{CRole* owner{};bool active{};int scene{};cqyh::supply::SalvageReceipts salvaged;};
std::map<int,Battle> battles;
#include "ws_auto_supply.inc"
using namespace cqyh::supply;
void TestSupply(){
    Options both{false,false,true,true};
    const int byClass[]={99999100,99999102,99999106,99999108,99999104,99999110,99999119};
    for(int c=0;c<7;++c){
        CRole r;r.cls=c;
        Refill(&r,both);
        assert(r.bag.gold==0 && r.bag.equipped==byClass[c] && r.bag.GetItemCount(382));
        r.bag.gold=3000000;
        for(int i=0;i<1000;++i)Refill(&r,both);
        assert(r.calls==2 && r.bag.gold==3000000);
    }
    for(int id:{352,357,382,387,412,417})for(int c:{1,2}){
        CRole r;r.bag.add(c,id);r.bag.equipped=421;
        Refill(&r,both);assert(!r.calls && r.bag.equipped==421);
    }
    for(int id:{421,99999100,99999118}){
        CRole r;r.bag.add(2,id);r.bag.add(1,357);
        Refill(&r,both);assert(!r.calls && r.bag.equipped==id);
    }
    CRole low;low.bag.gold=14999;
    Refill(&low,both);assert(!low.calls);
    low.bag.gold=15000;Refill(&low,both);
    assert(low.bag.gold==0 && low.calls==1 && low.bag.GetItemCount(382));
    CRole jam;jam.bag.jammed=true;jam.bag.gold=5000000;
    for(int i=0;i<10;++i)Refill(&jam,both);
    assert(jam.calls==2 && jam.bag.gold==4485000 && !jam.bag.equipped);
    CRole denied;
    denied.expired=true;Refill(&denied,both);assert(!denied.calls);
    denied.expired=false;denied.trading=true;Refill(&denied,both);assert(!denied.calls);
    denied.trading=false;denied.blocked=true;Refill(&denied,both);assert(denied.bag.gold==515000);
    denied.blocked=false;denied.bag.frees=0;Refill(&denied,both);assert(denied.bag.gold==515000);
    CRole probe;auto& shop=CNpcShopMgr::GetInstance();
    shop.rows[0].m_nCostItemID1=4;shop.rows[14].m_nCostValue1++;
    Refill(&probe,both);assert(!probe.calls);
    shop.rows[0].m_nCostItemID1=2;shop.rows[14].m_nCostValue1--;
    shop.rows[0].m_nIndex++;shop.rows[14].m_nIndex++;
    Refill(&probe,both);assert(!probe.calls);
    shop.rows[0].m_nIndex--;shop.rows[14].m_nIndex--;
    probe.level=20;Refill(&probe,both);assert(probe.calls==1&&!probe.bag.equipped);
    puts("PASS seven classes, gold, blocked map, bag full, changed prices, failed equip, 7000 repeat checks");
}
void TestTiers(){
    Options o{true,false,false,false,0};
    Info item{99930006};
    assert(MaySalvage(o,item));
    item.m_nTemplateID=99930018;assert(!MaySalvage(o,item));
    o.woma=true;assert(MaySalvage(o,item));
    const int attrs[]={2001,1001,11001,12001,8001,9001,21001,22001,48003,23001,53005,54005,51005,52005,49002,50002,55005,56005};
    for(int i=0;i<18;++i)for(int j=0;j<18;++j){
        item.attrs[0]=attrs[i];o.attributes=1u<<j;
        assert(MaySalvage(o,item)==(i==j));
    }
    item.attrs[4]=11001;o.attributes=4;
    assert(MaySalvage(o,item));
    item.m_nTemplateID=99930019;assert(!MaySalvage(o,item));
    item.m_nTemplateID=99990611;assert(!MaySalvage(o,item));
    item.m_nTemplateID=12345;assert(!MaySalvage(o,item));
    item.m_nTemplateID=99930006;
    item.m_wRune[0]=1;assert(!MaySalvage(o,item));
    item.m_wRune[0]=0;item.m_byLevelupTimes=1;assert(!MaySalvage(o,item));
    item.m_byLevelupTimes=0;item.m_nSoulID[0]=1;assert(!MaySalvage(o,item));
    item.m_nSoulID[0]=0;item.m_dwRoleID=1;assert(!MaySalvage(o,item));
    puts("PASS 18x18 attribute choices, fifth slot, mixed hits, valuable gear and unknown tier");
}
void TestPickup(){
    CRole r;
    Template t;t.m_nTemplateID=99930006;
    r.bag.add(1,99930006,&t);
    r.bag.add(1,99930006,&t);
    r.bag.inventory[1][1].m_iteminfo.m_llGuid=300;
    battles[1]={&r,true,5};
    auto pick=[&](){OnLoot(&r,300,99930006);};
    pick();assert(r.bag.decomposed<0);
    r.var[124]=0x1ccc880c;
    r.var[125]=0x9980000;
    r.var[78]=0x7c4;
    battles[1].active=false;pick();assert(r.bag.decomposed<0);
    battles[1].active=true;
    r.bag.frees=1;pick();assert(r.bag.decomposed<0);
    r.bag.frees=4;
    r.bag.inventory[1][1].m_iteminfo.attrs[0]=53005;
    pick();assert(r.bag.decomposed<0);
    r.bag.inventory[1][1].m_iteminfo.attrs[4]=11001;
    r.bag.denySalvage=true;
    pick();assert(!IsRepeatSalvage(&r,1,1));
    r.bag.denySalvage=false;
    pick();assert(r.bag.decomposed==1);
    pick();assert(r.bag.inventory[1].size()==1&&r.bag.inventory[1][0].m_iteminfo.m_llGuid==100);
    assert(IsRepeatSalvage(&r,1,1));
    assert(!IsRepeatSalvage(&r,1,0)&&!IsRepeatSalvage(&r,2,1));
    r.bag.add(1,99930019);
    if(!IsRepeatSalvage(&r,1,1))r.bag.Decompose(1,1);
    assert(r.bag.GetItem(1,1)->m_iteminfo.m_nTemplateID==99930019);
    CRole other;assert(!IsRepeatSalvage(&other,1,1));
    ++r.session;assert(!IsRepeatSalvage(&r,1,1));--r.session;
    ++r.scene;assert(!IsRepeatSalvage(&r,1,1));--r.scene;
    CGameWorld::GetInstance().frame+=CONVERT_TIME(1000)-1;
    assert(IsRepeatSalvage(&r,1,1));
    ++CGameWorld::GetInstance().frame;
    assert(!IsRepeatSalvage(&r,1,1));
    puts("PASS salvage replay, slot reuse, failure retry, expiry, scene, session and owner");
    puts("PASS unique fresh loot, pause, full bag, no duplicate and no existing gear");
}
int main(){
    setvbuf(stdout,nullptr,_IONBF,0);
    CRole r;
    auto set=[&](int sel,int bag,int shop){
        r.var[78]=sel;r.var[124]=bag;r.var[125]=shop;return ReadOptions(&r);
    };
    auto all=set(0x7c4,0x1ccc880c,0x9980000);
    assert(all.woma&&all.salvage&&all.buyGear&&all.buyPotion&&all.attributes==0x7c);
    auto gear=set(0x40,0xccc880c,0x1180000);
    assert(!gear.woma&&!gear.salvage&&gear.buyGear&&!gear.buyPotion&&gear.attributes==4);
    auto sun=set(0x404,0x1ccc880c,0x980000);
    assert(sun.woma&&sun.salvage&&!sun.buyGear&&sun.buyPotion&&sun.attributes==64);
    auto other=set(0,0,0xa180000);
    assert(!other.woma&&!other.salvage&&!other.buyGear&&!other.buyPotion);
    Refill(&r,other);assert(!r.calls);
    Refill(&r,sun);assert(r.calls==1&&r.bag.gold==500000&&!r.bag.equipped);
    Refill(&r,gear);assert(r.calls==2&&r.bag.gold==0&&r.bag.equipped==99999100);
    puts("PASS actual F12 samples, disabled switches, sun only, gear only");
    TestTiers();TestSupply();TestPickup();
    return 0;
}

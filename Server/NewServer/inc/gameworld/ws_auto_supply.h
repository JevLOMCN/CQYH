#pragma once
#include "ws_auto_salvage_tiers.h"
namespace cqyh::supply {
struct Options {
    bool salvage{}, woma{}, buyPotion{}, buyGear{};
    unsigned attributes{};
};
struct Product { int index, id, price; };
constexpr Product SunPack{15,382,15000};
constexpr bool IsSunSupply(int id){
    return id==352||id==357||id==382||id==387||id==412||id==417;
}
// Same order as the 18 checkboxes, not the internal character-stat enum.
constexpr int Attribute(int id){
    if(id<=0 || id%1000==0)return -1;
    switch(id/1000){
    case 2:case 4:case 6:case 45:case 47:return 0;
    case 1:case 3:case 5:case 44:case 46:return 1;
    case 11:return 2;
    case 12:return 3;
    case 7:case 8:return 4;
    case 9:case 10:return 5;
    case 21:return 6;
    case 22:return 7;
    case 48:return 8;
    case 23:return 9;
    case 28:case 53:return 10;
    case 29:case 54:return 11;
    case 51:return 12;
    case 52:return 13;
    case 49:return 14;
    case 50:return 15;
    case 55:return 16;
    case 56:return 17;
    default:return -1;
    }
}
}
namespace cqyh::supply {
// Only for missing rows. Compare destiny weapons to Destiny Blade and
// the other three Woma weapons to Magic Wand (equal item level and price).
constexpr int EquivalentRecipe(int id){
    switch(id){
    case 99900046:case 99900047:case 99900061:case 99900074:return 99900030;
    case 99900054:case 99900075:case 99900103:return 99900018;
    default:return 0;
    }
}
template<class Info> bool MaySalvage(const Options& o, const Info& item){
    if(!o.salvage || item.m_Exclusive || item.m_dwRoleID || item.m_dwCostMoney ||
       item.m_byLuck || item.m_byLevelupTimes || item.m_byLevelupPhyPoint ||
       item.m_byLevelupMagPoint || item.m_byLevelupTaoPoint || item.m_byLevelupTypeHidden ||
       item.m_byLevelupPointHidden || item.m_dwSocketCombination)
        return false;
    for(auto v:item.m_wRune)if(v)return false;
    for(auto v:item.m_nSoulID)if(v)return false;
    const auto t=Classify(item.m_nTemplateID);
    if(t==Tier::Keep || (t==Tier::Woma&&!o.woma))return false;
    bool has=false,match=false;
    for(unsigned slot=0;slot<5;++slot){
        int id=item.GetRandomAttribute(slot);
        if(!id)continue;
        has=true;
        int row=Attribute(id);
        if(row>=0 && (o.attributes & (1u<<row)))match=true;
    }
    return !has || match;
}
}
class CRole;
namespace cqyh::supply {
void OnLoot(CRole*,unsigned long long,int);
// The client sends a bag slot without the item's GUID. After a successful
// auto salvage, a delayed request must not consume a new occupant of that slot.
struct SalvageReceipts {
    struct Entry { unsigned frame{},session{}; int slot=-1; };
    Entry entries[16]{};
    unsigned cursor{};
    void record(unsigned frame,unsigned session,int slot){
        entries[cursor++%16]={frame,session,slot};
    }
    bool recent(unsigned frame,unsigned session,int slot,unsigned ttl) const {
        for(const auto& e:entries)
            if(e.slot==slot && e.session==session && frame-e.frame<ttl)return true;
        return false;
    }
};
bool IsRepeatSalvage(CRole*,int container,int slot);
template<class Role> Options ReadOptions(Role* role){
    // Saved F12 values, verified independently with the seven-class client.
    const unsigned selection=static_cast<unsigned>(role->GetClientVariable(78));
    const unsigned bag=static_cast<unsigned>(role->GetClientVariable(124));
    const unsigned shop=static_cast<unsigned>(role->GetClientVariable(125));
    return {(bag&(1u<<28))!=0,(selection&4u)!=0,
            (shop&(1u<<23))!=0,(shop&(1u<<24))!=0,(selection>>4)&0x3ffffu};
}
}

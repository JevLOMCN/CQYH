#include "ws_rune_transfer_names.h"
#include "ws_rune_transfer_quote.h"
#include "tabfile.h"
namespace WsRuneTransferCosts {
struct Cost { int cls=0,stone=0,count=0,gold=0,tier=0;UINT64 version=0; };
inline bool ValidCost(int id,const Cost& row) {
    static const int stones[]={21001,21002,21004,21005,21003,21006,21007};
    return row.cls>=0&&row.cls<7&&WsRuneWeaponSupport::ClassOf(id)==row.cls&&
        row.stone==stones[row.cls]&&row.count>0&&row.count<=32767&&row.gold>0&&row.gold<=2000000000&&row.tier>0;
}
const Cost* Find(int id) {
    static const std::map<int,Cost> costs=[] {
        std::map<int,Cost> result;CTabFile table;char path[1024];
        snprintf(path,sizeof(path),"%s/setting/rune_transfer_costs.txt",CGameWorld::GetInstance().GetConfigPath());
        if(!table.Init(path,1))return result;
        for(int row=0;row<table.GetRowCount();++row) {
            int id=0;Cost cost;
            if(!table.ReadData("WeaponID",row,id))return std::map<int,Cost>{};
            if(!id)continue;
            if(!table.ReadData("Class",row,cost.cls)||!table.ReadData("StoneItemID",row,cost.stone)||
               !table.ReadData("StoneCount",row,cost.count)||!table.ReadData("GoldCost",row,cost.gold)||
               !table.ReadData("Tier",row,cost.tier)||!ValidCost(id,cost)||!result.emplace(id,cost).second)
                return std::map<int,Cost>{};
        }
        // No partially loaded price list, implicit fallback or guessed prices.
        if(result.size()!=84)return std::map<int,Cost>{};
        UINT64 version=14695981039346656037ull;
        for(const auto& row:result)for(int value:{row.first,row.second.cls,row.second.stone,row.second.count,row.second.gold,row.second.tier})
            for(unsigned shift=0;shift<32;shift+=8){version^=static_cast<unsigned char>(static_cast<UINT32>(value)>>shift);version*=1099511628211ull;}
        for(auto& row:result)row.second.version=version;
        return result;
    }();
    const auto it=costs.find(id);return it==costs.end()?nullptr:&it->second;
}
}

namespace WsRuneTransferQuote {
struct ItemSnapshot {
    UINT64 guid=0;int id=0;UINT32 progress=0;unsigned bind=0;UINT16 runes[6]{};
    static ItemSnapshot Read(const Item* item) {
        ItemSnapshot result;if(!item)return result;const auto& info=item->m_iteminfo;
        result.guid=info.m_llGuid;result.id=info.m_nTemplateID;result.progress=info.m_dwCostMoney;result.bind=info.m_byBindType;
        for(int i=0;i<6;++i)result.runes[i]=info.m_wRune[i];return result;
    }
    bool Same(const Item* item)const {
        const auto now=Read(item);if(guid!=now.guid||id!=now.id||progress!=now.progress||bind!=now.bind)return false;
        for(int i=0;i<6;++i)if(runes[i]!=now.runes[i])return false;return true;
    }
};
struct Quote {
    CRole* owner=nullptr;UINT32 role=0,session=0;CScene* scene=nullptr;INT64 until=0;
    unsigned token=0;UINT8 sc=0,ss=0,tc=0,ts=0;ItemSnapshot source,target;WsRuneTransferCosts::Cost price;
};
std::map<UINT32,Quote>& Quotes(){static auto* value=new std::map<UINT32,Quote>;return *value;}
thread_local const Quote* CommitPermit=nullptr;
bool SamePrice(const WsRuneTransferCosts::Cost& a,const WsRuneTransferCosts::Cost& b){return a.cls==b.cls&&a.stone==b.stone&&a.count==b.count&&a.gold==b.gold&&a.tier==b.tier&&a.version==b.version;}
bool Matches(const Quote& q,CRole* role,UINT8 sc,UINT8 ss,UINT8 tc,UINT8 ts,const WsRuneTransferCosts::Cost& price) {
    return role&&q.owner==role&&q.role==role->GetObjID()&&q.session==role->GetSessionID()&&q.scene&&q.scene==role->GetScene()&&
        q.until>=CGameWorld::GetInstance().GetGameFrame()&&q.sc==sc&&q.ss==ss&&q.tc==tc&&q.ts==ts&&SamePrice(q.price,price)&&
        q.source.Same(role->GetItemBag()->GetItem(sc,ss))&&q.target.Same(role->GetItemBag()->GetItem(tc,ts));
}
int Authorize(CRole* role,UINT8 sc,UINT8 ss,UINT8 tc,UINT8 ts,const WsRuneTransferCosts::Cost& price) {
    if(CommitPermit){const auto* permit=std::exchange(CommitPermit,nullptr);return Matches(*permit,role,sc,ss,tc,ts,price)?errSuccess:errItemCannotUse;}
    auto& quotes=Quotes();quotes.erase(role->GetObjID());if(!role->GetScene())return errItemCannotUse;
    // Keep abandoned quotations bounded; expiry and sessions are rechecked on use.
    const auto frame=CGameWorld::GetInstance().GetGameFrame();for(auto it=quotes.begin();it!=quotes.end();)if(it->second.until<frame)it=quotes.erase(it);else ++it;
    static unsigned serial=0;if(serial+1>=TokenCount)return errItemCannotUse;++serial;
    Quote q;q.owner=role;q.role=role->GetObjID();q.session=role->GetSessionID();q.scene=role->GetScene();q.until=frame+CONVERT_TIME(60000);q.token=serial;q.sc=sc;q.ss=ss;q.tc=tc;q.ts=ts;q.price=price;
    auto* source=role->GetItemBag()->GetItem(sc,ss);auto* target=role->GetItemBag()->GetItem(tc,ts);q.source=ItemSnapshot::Read(source);q.target=ItemSnapshot::Read(target);
    const auto text=[](const char8_t* value){return reinterpret_cast<const char*>(value);};
    std::string dialog=text(u8"<#Dft>铭文传承最后确认<br>目标武器：");dialog+=WsRuneTransferNames::Weapon(q.target.id);
    dialog+=text(u8"<br>消耗");dialog+=WsRuneTransferNames::Stone(price.cls);dialog+=text(u8"：");dialog+=std::to_string(price.count);dialog+=text(u8"个<br>消耗金币：");dialog+=std::to_string(price.gold);
    dialog+=text(u8"<br>确认后，来源武器当前铭文将移到目标武器，并覆盖目标当前铭文。报价60秒内有效。<br><#SO:");dialog+=std::to_string(ConfirmBase+serial);dialog+=text(u8">确认传承<#SO/><#SO:");dialog+=std::to_string(CancelBase+serial);dialog+=text(u8">取消<#SO/>");
    quotes[q.role]=q;if(!CCliMessageHandler::GetInstance().DoOpenDialog(role,0,dialog.c_str())){quotes.erase(q.role);return errItemCannotUse;}
    return QuoteOnly;
}
int Select(CRole* role,int option) {
    if(!role||!IsOption(option))return errItemCannotUse;
    const bool cancel=option>CancelBase;const unsigned token=static_cast<unsigned>(option-(cancel?CancelBase:ConfirmBase));
    auto& quotes=Quotes();auto it=quotes.find(role->GetObjID());
    if(it==quotes.end()||it->second.token!=token)return errItemCannotUse;
    const Quote quote=it->second;quotes.erase(it); // Consume before every validation or mutation, including cancellation.
    const auto* price=WsRuneTransferCosts::Find(quote.target.id);
    if(!price||!Matches(quote,role,quote.sc,quote.ss,quote.tc,quote.ts,*price))return errItemCannotUse;
    if(cancel)return QuoteOnly;
    CommitPermit=&quote;const int result=role->GetItemBag()->WsRuneInherit(quote.sc,quote.ss,quote.tc,quote.ts);CommitPermit=nullptr;
    return result;
}
}

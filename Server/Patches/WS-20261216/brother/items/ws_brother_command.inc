// Include once at translation-unit scope, after ws_brother.h and native game headers.
#include <algorithm>
#include <cstdio>
namespace cqyh::brother {
namespace flags {
constexpr int Slot=1068;
struct Row { int skill,cap,cd,rank,size,make,repair,upgrade,stone,runes,fragments; };
constexpr Row costs[15]={
#include "ws_brother_costs.inc"
};
constexpr bool Valid(int id){return id>=1&&id<=3;}
constexpr const Row& Rule(int id,int grade){return costs[(id-1)*5+grade];}
constexpr int Required(int id){return id==1?30000:id==2?4000:50000;}
constexpr unsigned Shift(int id){return (id-1)*8;}
constexpr unsigned Read(unsigned state,int id){return (state>>Shift(id))&255u;}
constexpr unsigned Write(unsigned state,int id,int grade,int count){
    return (state&~(255u<<Shift(id)))|((unsigned((grade+1)*16+count))<<Shift(id));
}
constexpr unsigned Activate(unsigned state,int id){return (state&0xffffffu)|(unsigned(id)<<24);}
static_assert(Read(Write(Write(0,1,4,15),3,2,6),1)==95 && Read(Write(0,3,2,6),3)==54);
static_assert((Activate(Activate(0,2),1)>>24)==1);
const char* Txt(const char8_t* s){return reinterpret_cast<const char*>(s);}
const char* Name(int id){return Txt(id==1?u8"兄弟召唤令":id==2?u8"兄弟协助令":u8"兄弟同心令");}
bool Eligible(CRole* r,int id){
    return Valid(id)&&Members(r)>0&&Members(r)>=Rule(id,0).size&&Total(r)>=Required(id);
}
struct Plan {
    struct Entry {int item,qty;};
    Entry entries[16]{};
    int used=0;
    bool Pick(CItemBag* bag,const int* choices,int count,int qty){
        for(int i=0;qty>0&&i<count;++i){
            const int available=bag->GetItemCount(choices[i]);
            const int take=(std::min)(qty,available);
            if(take<=0)continue;
            if(used>=16)return false;
            entries[used++]={choices[i],take};
            qty-=take;
        }
        return qty==0;
    }
    bool Charge(CItemBag* bag,int gold){
        if(gold && bag->SubMoney(MONEYTYPE_02,gold,MONEYLOG_EXCHANGE,4811)!=errSuccess)return false;
        for(int i=0;i<used;++i){
            const auto& e=entries[i];
            if(bag->DeleteItemId(e.item,static_cast<INT16>(e.qty),ITEMLOG_EXCHANGE,FALSE,4811)!=errSuccess){
                if(gold)bag->AddMoney(MONEYTYPE_02,gold,MONEYLOG_EXCHANGE,4811);
                for(int k=0;k<i;++k)bag->AddItem(entries[k].item,entries[k].qty,ITEMLOG_EXCHANGE,4811,TRUE);
                return false;
            }
        }
        return true;
    }
};
}
int ActiveFlag(CRole* r){return r?int((unsigned(r->GetVariable(flags::Slot))>>24)&3u):0;}
int FlagQuality(CRole* r,int id){
    if(!r||!flags::Valid(id))return -1;
    const auto v=flags::Read(r->GetVariable(flags::Slot),id);
    const int q=int(v>>4)-1;
    return q>=0&&q<5&&int(v&15)<=flags::Rule(id,q).cap?q:-1;
}
int FlagCharges(CRole* r,int id){
    return FlagQuality(r,id)<0?0:int(flags::Read(r->GetVariable(flags::Slot),id)&15u);
}
int FlagCooldown(CRole* r,int id){
    const int q=FlagQuality(r,id);
    return q<0?0:flags::Rule(id,q).cd;
}
bool SpendFlag(CRole* r,int id){
    const int count=FlagCharges(r,id);
    if(!count||ActiveFlag(r)!=id||!flags::Eligible(r,id))return false;
    r->SetVariable(flags::Slot,flags::Write(r->GetVariable(flags::Slot),id,FlagQuality(r,id),count-1));
    CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);
    return true;
}
bool Command(CRole* r,CNpc* n,int option,int& result){
    if(option<877100||option>877199||!r||!n||!n->GetNpcData()||n->GetNpcData()->nTemplateID!=4811)return false;
    result=r->CanInteract(n);
    if(result!=errSuccess)return true;
    auto tell=[&](const char* s){CCliMessageHandler::GetInstance().DoOpenDialog(r,n->GetObjID(),s);return true;};
    auto say=[&](const char8_t* s){return tell(flags::Txt(s));};
    if(!r->GetScene()||r->GetScene()!=n->GetScene()||r->IsDead()||r->GetMoveState()==CMS_STALL||r->GetTrade()->IsTrading())
        return say(u8"请在结义官身边结束交易或摆摊后再试。");
    if(Members(r)<=0)return say(u8"请先创建或加入兄弟会。");
    if(option==877100)return say(u8"请选择兄弟令。多种职业的材料可混合使用，将按道具编号从小到大扣除。<#SO:877101>兄弟召唤令<#SO/><#SO:877102>兄弟协助令<#SO/><#SO:877103>兄弟同心令<#SO/>");
    const int id=option%10;
    if(!flags::Valid(id))return say(u8"请重新选择兄弟令。");
    const int q=FlagQuality(r,id),count=FlagCharges(r,id),action=(option-877100)/10;
    const auto& rule=flags::Rule(id,q<0?0:q);
    char msg[768]{};
    if(action==0){
        if(q<0)snprintf(msg,sizeof(msg),flags::Txt(u8"%s尚未获得。制作需要对应图纸1张、任意职业铭文石%d个、特级装备碎片%d个、金币%d。<#SO:%d>确认制作<#SO/><#SO:877100>返回<#SO/>"),
            flags::Name(id),rule.runes,rule.fragments,rule.make,877110+id);
        else{
            char upgrade[340]{};
            if(q<4)snprintf(upgrade,sizeof(upgrade),flags::Txt(u8"<br>进阶需要对应图纸1张、任意职业铭文石300个、任意职业装备精粹20个、特级装备碎片2000个、金币%d。<#SO:%d>确认进阶<#SO/>"),rule.upgrade,877140+q*10+id);
            snprintf(msg,sizeof(msg),flags::Txt(u8"%s%d阶，剩余%d/%d次，冷却%d分钟，%s。激活需全会情谊%d，成员至少%d人。<br>每修复一次消耗金坚石%d个、金币%d。%s<#SO:%d>修复一次<#SO/><#SO:%d>尽量修满<#SO/><#SO:%d>激活<#SO/><#SO:877100>返回<#SO/>"),
                flags::Name(id),q+1,count,rule.cap,rule.cd/60,flags::Txt(ActiveFlag(r)==id?u8"已激活":u8"未激活"),flags::Required(id),(std::max)(1,rule.size),rule.stone,rule.repair,upgrade,877120+id,877130+id,877180+id);
        }
        return tell(msg);
    }
    auto store=[&](unsigned state){
        r->SetVariable(flags::Slot,static_cast<int>(state));
        CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);
        return Command(r,n,877100+id,result);
    };
    const unsigned state=r->GetVariable(flags::Slot);
    if(action==8){
        if(!count)return say(u8"请先制作或修复该兄弟令。");
        if(!flags::Eligible(r,id))return say(u8"兄弟关系或成员人数不足，暂时无法激活。");
        return store(flags::Activate(state,id));
    }
    auto* bag=r->GetItemBag();
    flags::Plan plan;
    int gold=0,grade=q,charges=count;
    if(action==2||action==3){
        if(q<0||count>=rule.cap)return say(u8"未获得该令或使用次数已满。");
        const int stone=22004;
        int times=action==2?1:rule.cap-count;
        times=(std::min)(times,int(bag->GetItemCount(stone))/rule.stone);
        if(rule.repair)times=(std::min)(times,int(bag->GetMoney(MONEYTYPE_02,TRUE)/rule.repair));
        if(times<1||!plan.Pick(bag,&stone,1,times*rule.stone))return say(u8"金坚石或金币不足。");
        gold=rule.repair*times;
        charges+=times;
    }else{
        const bool make=action==1;
        if(make?q!=-1:(q<0||q>=4||action!=4+q))return say(u8"兄弟令状态已变化，请重新查看。");
        const int runes[]={21001,21002,21003,21004,21005,21006,21007};
        const int essences[]={110006,110007,110008,110009,110010,110013,110014};
        const int paper=22000+id,fragments=110011;
        if(!plan.Pick(bag,&paper,1,1)||!plan.Pick(bag,&fragments,1,make?rule.fragments:2000)||
            !plan.Pick(bag,runes,7,make?rule.runes:300)||(!make&&!plan.Pick(bag,essences,7,20)))
            return say(u8"图纸或材料不足，请核对背包和资源包。");
        gold=make?rule.make:rule.upgrade;
        grade=q+1;
        charges=flags::Rule(id,grade).cap-(make?0:rule.cap-count);
    }
    if(!plan.Charge(bag,gold))return say(u8"金币不足或材料发生变化，操作未完成。");
    return store(flags::Write(state,id,grade,charges));
}
}

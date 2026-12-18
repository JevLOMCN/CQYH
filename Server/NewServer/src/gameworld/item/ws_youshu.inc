// NPC 6441. The native panel and the explicit slot preview share the same
// recipe table and inventory commit. No player-supplied counts or output IDs.
namespace YouShu {
#define Y(x) reinterpret_cast<const char*>(u8##x)
struct Recipe {int key,tier,base,stone,essence,result,cost;const char *weaponName,*stoneName,*essenceName,*name;};
struct Grind {int gem,result;const char *page,*name;};
#include "ws_youshu_data.inc"
struct Part {UINT8 bag,slot;int count;ItemInfo snapshot;};
struct Offer {
    int code{},index{},stones{};unsigned until{};UINT64 session{};CNpc* npc{};
    std::vector<Part> parts;
};
static std::map<unsigned,Offer> offers;
static int next=851000;
static std::string option(int n,const std::string& label){
    return "<#SO:"+std::to_string(n)+">"+label+"<#SO/>";
}
}
INT32 CItemBag::WsYouShu(int op,const unsigned char* request){
    using namespace YouShu;
    using std::to_string;
    auto* r=m_pOwner;
    if(!r||r->IsLoading()||r->IsDead()||r->GetMoveState()==CMS_STALL||r->GetTrade()->IsTrading())return errItemCannotUse;
    auto* npc=CGameWorld::GetInstance().FindNpc(r->GetInteractNpc());
    if(!npc||!npc->GetNpcData()||npc->GetNpcData()->nTemplateID!=6441||r->CanInteract(npc)!=errSuccess)return errNpcNotFound;
    auto& h=CCliMessageHandler::GetInstance();
    const auto who=r->GetObjID(),now=CGameWorld::GetInstance().GetGameTime();
    auto show=[&](std::string msg)->INT32{
        h.DoOpenDialog(r,npc->GetObjID(),(std::string("<#Dft>")+msg).c_str());return errSuccess;
    };
    auto back=option(850000,Y("返回游叔"));
    auto fail=[&](std::string msg){return show(msg+back);};
    if(offers.size()>256){
        for(auto it=offers.begin();it!=offers.end();)
            if(it->second.until<=now)it=offers.erase(it);else ++it;
    }
    Offer old;
    auto found=offers.find(who);
    if(found!=offers.end()){old=found->second;offers.erase(found);}
    if(op==0||op==850000)return show(page666482);
    if(op>=850001&&op<=850003){
        const char* pages[]={page700554,page700555,page700556};
        return show(std::string(pages[op-850001])+option(op+20,Y("查看配方并按背包格合成"))+back);
    }
    if(op==850004)return show(std::string(page700628)+back);
    if(op>=850010&&op<850017){
        Offer a{};a.code=op;a.session=r->GetSessionID();a.npc=npc;a.until=now+60;offers[who]=a;
        return show(std::string(grinds[op-850010].page)+option(850004,Y("返回研磨")));
    }
    if(op>=850021&&op<=850023){
        std::string page=Y("请选择目标武器。每次消耗六件同款武器，最多替换四件。");
        for(int i=0;i<21;++i)if(recipes[i].tier==op-850013)page+=option(850200+i,recipes[i].name);
        return show(page+back);
    }
    if(op>=850200&&op<850221){
        const auto& f=recipes[op-850200];
        std::string page=std::string(f.name)+Y("需要")+f.essenceName+" ×"+to_string(f.cost)+Y("。请选择材料，下一步确认格号。");
        for(int i=0;i<=4;++i)page+=option(850300+5*(op-850200)+i,std::string(f.weaponName)+" ×"+to_string(6-i)+(i?std::string(" + ")+f.stoneName+" ×"+to_string(i):""));
        return show(page+back);
    }
    const bool grind=op>=850100&&op<850114;
    const bool preview=op>=850300&&op<850405;
    const bool confirm=op>=851000&&op<860000;
    if((grind||confirm)&&(old.session!=r->GetSessionID()||old.until<=now||old.npc!=npc))
        return fail(Y("确认已过期，请重新选择。"));
    int ix=-1,stones=0,amount=1,out=0;const char* label=nullptr;
    std::vector<Part> plan;
    bool bound=false;
    auto take=[&](int c,int slot,int id,int count)->bool{
        if((c!=CONSLOT_DEFAULT&&c!=CONSLOT_RESOURCE)||slot<0||slot>=m_con_sizes[c])return false;
        auto* it=GetItem(c,slot);
        if(!it||!it->m_pTemplate||it->m_pTemplate->m_nTemplateID!=id||count<1)return false;
        const auto& info=it->m_iteminfo;
        const bool stack=it->m_pTemplate->m_byDurType==DURTYPE_STACK;
        if(info.m_nCurDur<=0||(!stack&&(count!=1||info.m_nMaxDur<EQUIP_DUR_MULTIPLIER)))return false;
        for(auto& p:plan)if(p.snapshot.m_llGuid==info.m_llGuid){
            if(!stack||p.bag!=c||p.slot!=slot||info.m_nCurDur-p.count<count)return false;
            p.count+=count;return true;
        }
        if(stack&&info.m_nCurDur<count)return false;
        bound|=info.m_byBindType==BINDTYPE_BINDED||info.m_byBindType==BINDTYPE_BOP;
        plan.push_back({UINT8(c),UINT8(slot),count,info});return true;
    };
    auto gather=[&](int id,int need){
        for(int c:{int(CONSLOT_DEFAULT),int(CONSLOT_RESOURCE)})
            for(int i=0;i<m_con_sizes[c]&&need>0;++i){
                auto* it=GetItem(c,i);
                if(!it||it->m_iteminfo.m_nTemplateID!=id)continue;
                auto& v=it->m_iteminfo;
                if(it->m_pTemplate->m_byType==ITEMTYPE_EQUIP){
                    if(c!=CONSLOT_DEFAULT||v.m_byLuck||v.m_byLevelupTimes||v.m_dwRoleID)continue;
                    bool rare=false;
                    for(int k=0;k<5;k++)rare|=v.GetRandomAttribute(k)!=0;
                    for(auto k:v.m_wRune)rare|=k!=0;
                    for(auto k:v.m_nSoulID)rare|=k!=0;
                    if(rare)continue;
                }
                int n=it->m_pTemplate->m_byDurType==DURTYPE_STACK?(std::min)(need,int(v.m_nCurDur)):1;
                if(take(c,i,id,n))need-=n;
            }
        return need==0;
    };
    if(grind){
        int i=(op-850100)/2;
        if(old.code!=850010+i)return fail(Y("请重新选择研磨种类。"));
        const auto& g=grinds[i];int n=op%2?10:1;
        if(!gather(g.gem,n))return fail(Y("研磨需要的灵石不足。"));
        out=g.result;amount=n*5;label=g.name;
    }else{
        if(request){
            unsigned key=0;std::memcpy(&key,request+2,4);
            for(int i=0;i<21;++i)if(unsigned(recipes[i].key)==key)ix=i;
        }else if(preview){ix=(op-850300)/5;stones=(op-850300)%5;}
        else if(confirm&&old.code==op){ix=old.index;stones=old.stones;}
        if(ix<0||ix>=21)return fail(Y("配方或确认已失效，请重新选择。"));
        const auto& f=recipes[ix];out=f.result;label=f.name;
        if(request){
            for(int i=0;i<7;++i){
                int c=request[6+i],slot=request[13+i];
                if(i<6&&c!=CONSLOT_DEFAULT&&!(i>=2&&c==CONSLOT_RESOURCE))return fail(Y("请使用背包中的材料。"));
                if(i==6){
                    if(!take(c,slot,f.essence,f.cost))return fail(std::string(f.essenceName)+Y("不足，需要 ")+to_string(f.cost)+Y(" 份。可按背包格合并多组材料。"));
                }else if(!(c==CONSLOT_DEFAULT&&take(c,slot,f.base,1))&&!(i>=2&&take(c,slot,f.stone,1)))
                    return fail(Y("材料不匹配、重复或耐久过低。前两格必须放同款武器。"));
            }
        }else{
            if(!gather(f.base,6-stones)||!gather(f.stone,stones)||!gather(f.essence,f.cost))
                return fail(Y("材料不足。自动选料跳过强化、幸运、署名、铭文、镶嵌和极品武器。特殊装备请用原面板手动选择。"));
            if(preview){
                Offer a{};a.code=YouShu::next++;if(YouShu::next>=860000)YouShu::next=851000;
                a.index=ix;a.stones=stones;a.parts=plan;a.session=r->GetSessionID();a.npc=npc;a.until=now+45;
                std::string msg=std::string(Y("永久消耗背包中的"))+f.weaponName+Y("，格号：");
                for(auto& p:plan)if(p.snapshot.m_nTemplateID==f.base)msg+=to_string(p.slot+1)+" ";
                if(stones)msg+=std::string("<br>")+f.stoneName+" ×"+to_string(stones);
                msg+=std::string("<br>")+f.essenceName+" ×"+to_string(f.cost)+Y("，不收金币。");
                if(bound)msg+=Y("含绑定材料，产物绑定。");
                offers[who]=a;
                return show(msg+option(a.code,std::string(Y("确认合成"))+f.name)+option(850000,Y("取消")));
            }
            if(old.parts.size()!=plan.size())return fail(Y("背包已变化，请重新确认。"));
            for(size_t i=0;i<plan.size();++i)if(plan[i].count!=old.parts[i].count||std::memcmp(&plan[i].snapshot,&old.parts[i].snapshot,sizeof(ItemInfo)))
                return fail(Y("背包已变化，请重新确认。"));
        }
    }
    int slot=0;while(slot<m_con_sizes[CONSLOT_DEFAULT]&&GetItem(CONSLOT_DEFAULT,slot))++slot;
    if(slot>=m_con_sizes[CONSLOT_DEFAULT])return fail(Y("请先留出一个背包空格。"));
    auto* result=CItemMgr::GetInstance().GenerateItem(out,amount);
    if(!result)return fail(Y("物品生成失败，材料已保留。"));
    if(bound||result->m_iteminfo.m_byBindType==BINDTYPE_BOP)result->m_iteminfo.m_byBindType=BINDTYPE_BINDED;
    if(AddItemToDefaultCon(result,CONSLOT_DEFAULT,slot,ITEMLOG_COMPOSE)!=errSuccess){
        CItemMgr::GetInstance().DestroyItem(result);return fail(Y("背包无法放入，材料已保留。"));
    }
    // Single world thread. All stacks are aggregated and validated before this commit.
    for(const auto& p:plan){
        auto* it=GetItem(p.bag,p.slot);
        bool empty=it->m_pTemplate->m_byDurType!=DURTYPE_STACK||it->m_iteminfo.m_nCurDur==p.count;
        if(empty){m_cons[p.bag].erase(p.slot);h.DoSendItemDelete(r,p.bag,p.slot);}
        else{it->m_iteminfo.m_nCurDur-=p.count;h.DoSendItemChange(r,it);}
        int id=p.snapshot.m_nTemplateID;
        if(it->m_pTemplate->m_byLog)h.DoDLLogItem(who,r->GetServerGroup(),p.snapshot.m_llGuid,id,p.count,ITEMLOG_COMPOSE,empty?ITEMACTION_DEL:ITEMACTION_DEC,0);
        if(it->m_pTemplate->m_byStat)h.DoDLStatItem(r->GetServerGroup(),id,p.count,0);
        if(empty)CItemMgr::GetInstance().DestroyItem(it);
    }
    CheckWeight();
    if(!grind)CStatistic::GetInstance().OnComposeItem(r,result->m_pTemplate->m_byColor,1);
    h.DoSaveRole(r,FALSE);
    if(request){
        const UINT16 ack=274;h.DoWsAppearance(r,ack,reinterpret_cast<const char*>(&ack),2,FALSE);
        return errSuccess;
    }
    return show(std::string(grind?Y("研磨成功，获得"):Y("合成成功，获得"))+label+" ×"+to_string(amount)+(grind?option(850004,Y("继续研磨")):"")+back);
}
#undef Y


#include "ws_peng_rules.h"
namespace Peng {
struct Quote {
    int token{},action{};
    unsigned until{};
    UINT64 session{};
    CNpc* npc{};
    ItemInfo snapshot{};
};
static std::map<unsigned,Quote> quotes;
static int serial=861000;
constexpr int DailyEssence=1934;
constexpr int DustCost=20;
}
INT32 CItemBag::WsPeng(int op){
    using namespace Peng;
    using std::string;
    using std::to_string;
    auto* r=m_pOwner;
    if(!r||r->IsLoading()||r->IsDead()||r->GetMoveState()==CMS_STALL||r->GetTrade()->IsTrading())return errItemCannotUse;
    auto& world=CGameWorld::GetInstance();
    auto* npc=world.FindNpc(r->GetInteractNpc());
    if(!npc||!npc->GetNpcData()||npc->GetNpcData()->nTemplateID!=6476||!r->GetScene()||
       r->GetScene()->GetSceneTempID()!=147||r->CanInteract(npc)!=errSuccess)return errNpcNotFound;
    auto& h=CCliMessageHandler::GetInstance();
    auto show=[&](const string& msg)->INT32{
        h.DoOpenDialog(r,npc->GetObjID(),(string("<#Dft>")+msg).c_str());return errSuccess;
    };
    const string back=reinterpret_cast<const char*>(u8"<#SO:860000>返回鹏仔<#SO/>");
    auto fail=[&](const string& msg){return show(msg+back);};
    const auto who=r->GetObjID(),now=world.GetGameTime();
    if(quotes.size()>256){
        for(auto it=quotes.begin();it!=quotes.end();)
            if(it->second.until<=now)it=quotes.erase(it);else ++it;
    }
    Quote old;
    auto it=quotes.find(who);
    if(it!=quotes.end()){old=it->second;quotes.erase(it);}
    const bool confirmed=op>=861000;
    if(confirmed){
        if(op!=old.token||old.until<=now||old.session!=r->GetSessionID()||old.npc!=npc)
            return fail(reinterpret_cast<const char*>(u8"确认已过期，请重新选择。"));
        op=old.action;
    }
    auto preview=[&](const string& msg,Item* item){
        if(serial>=870000)serial=861000;
        Quote q{};q.action=op;q.token=serial++;q.npc=npc;q.session=r->GetSessionID();q.until=now+60;
        if(item)q.snapshot=item->m_iteminfo;
        quotes[who]=q;
        return show(msg+YouShu::option(q.token,reinterpret_cast<const char*>(u8"确认"))+YouShu::option(860000,reinterpret_cast<const char*>(u8"取消")));
    };
    switch(op){
    case 860000:return show(std::string(reinterpret_cast<const char*>(u8"这位勇士，如果你想提升祖玛档及以上防具/配饰/首饰的强度，找我就对了。<br>提醒：请确保将想要升级的装备穿戴在身上<#SO:860001>升级防具<#SO/><#SO:860002>升级配饰<#SO/><#SO:860004>升级首饰<#SO/><#SO:874000>提炼装备<#SO/><#SO:860003>兑换装备精粹<#SO/><#SO:860005>合成装备精粹<#SO/>")));
case 860001:return show(std::string(reinterpret_cast<const char*>(u8"请选择您想升级的防具类型。<#SO:860101>升级衣服<#SO/><#SO:860102>升级头盔<#SO/><#SO:860103>升级腰带<#SO/><#SO:860104>升级鞋子<#SO/>"))+back);
case 860002:return show(std::string(reinterpret_cast<const char*>(u8"请选择您想升级的配饰类型。<#SO:860105>升级肩甲<#SO/><#SO:860106>升级护腕<#SO/><#SO:860107>升级背饰<#SO/><#SO:860108>升级玉佩<#SO/>"))+back);
case 860004:return show(std::string(reinterpret_cast<const char*>(u8"请选择您想升级首饰类型。<#SO:860006>升级戒指<#SO/><#SO:860111>升级项链<#SO/><#SO:860007>升级手镯<#SO/>"))+back);
case 860005:return show(std::string(reinterpret_cast<const char*>(u8"阁下若是拥有20个装备精尘也可以在我这合成1个装备精粹，合成每日不限次数。<br>提醒：绑定的装备精尘无法与非绑定的装备精尘混合合成，合成的装备精粹将按照使用的材料来确定是否绑定<#SO:860201>合成圣战装备精粹x1<#SO/><#SO:860202>合成法神装备精粹x1<#SO/><#SO:860203>合成天尊装备精粹x1<#SO/><#SO:860204>合成影刺装备精粹x1<#SO/><#SO:860205>合成箭灵装备精粹x1<#SO/><#SO:860206>合成龙枪装备精粹x1<#SO/><#SO:860207>合成妖师装备精粹x1<#SO/>"))+back);
case 860006:return show(std::string(reinterpret_cast<const char*>(u8"请选择您想升级的部位。<#SO:860109>升级戒指(左)<#SO/><#SO:860110>升级戒指(右)<#SO/>"))+back);
case 860007:return show(std::string(reinterpret_cast<const char*>(u8"请选择您想升级的部位。<#SO:860112>升级手镯(左)<#SO/><#SO:860113>升级手镯(右)<#SO/>"))+back);

    }
    struct Part {UINT8 bag,slot;int count;};
    std::vector<Part> parts;
    auto gather=[&](int id,int need,int binding){
        for(int bag:{int(CONSLOT_DEFAULT),int(CONSLOT_RESOURCE)})
            for(int i=0;i<m_con_sizes[bag]&&need>0;++i){
                auto* m=GetItem(bag,i);
                if(!m||m->m_iteminfo.m_nTemplateID!=id)continue;
                const auto& v=m->m_iteminfo;
                bool bound=v.m_byBindType==BINDTYPE_BINDED||v.m_byBindType==BINDTYPE_BOP;
                if(binding>=0&&int(bound)!=binding)continue;
                int n=m->m_pTemplate->m_byDurType==DURTYPE_STACK?(std::min)(need,int(v.m_nCurDur)):1;
                if(n>0){parts.push_back({UINT8(bag),UINT8(i),n});need-=n;}
            }
        return need==0;
    };
    // Only validated, disjoint stacks. All mutations run on the world thread.
    auto consume=[&](EItemLog reason){
        for(auto p:parts){
            const int rc=DeleteItemPos(p.bag,p.slot,INT16(p.count),reason,0);
            LOG_CHECK_ERROR(rc==errSuccess);
        }
        CheckWeight();
    };
    if(op>=860401&&op<=860407){op-=200;return preview(string(reinterpret_cast<const char*>(u8"消耗 20 个非绑定同职业精尘合成非绑定精粹。")),nullptr);}
    if(op==860003||(op>=860201&&op<=860207)||(op>=860301&&op<=860307)){
        const bool daily=op==860003;
        const int ids[]={110006,110007,110008,110009,110010,110013,110014};
        const char* labels[]={reinterpret_cast<const char*>(u8"圣战"),reinterpret_cast<const char*>(u8"法神"),reinterpret_cast<const char*>(u8"天尊"),reinterpret_cast<const char*>(u8"影刺"),reinterpret_cast<const char*>(u8"箭灵"),reinterpret_cast<const char*>(u8"龙枪"),reinterpret_cast<const char*>(u8"妖师")};
        const int classes[]={clsWarrior,clsMage,clsTaoist,clsRogue,clsArcher,clsSpear,clsSorcerer};
        int index=op%100-1;
        if(daily){
            index=0;while(index<7&&classes[index]!=r->GetClass())++index;
            if(index==7)return fail(reinterpret_cast<const char*>(u8"我这里暂时没有阁下所需的装备精粹。"));
        }
        int stamp=int((INT64(now)+world.GetTimeZone())/86400);
        if(daily&&r->GetVariable(DailyEssence)==stamp)return fail(reinterpret_cast<const char*>(u8"阁下今日已经兑换过一次装备精粹啦，请明日再来吧。"));
        bool bound=op>=860301;
        const string label=string(labels[index])+reinterpret_cast<const char*>(u8"装备精粹");
        if(!daily&&!bound&&!confirmed)
            return show(string(reinterpret_cast<const char*>(u8"同职业精尘 20 个合成 1 个"))+label+reinterpret_cast<const char*>(u8"，绑定与非绑定材料不可混用。")+
                YouShu::option(op+100,reinterpret_cast<const char*>(u8"使用绑定精尘"))+YouShu::option(op+200,reinterpret_cast<const char*>(u8"使用非绑定精尘"))+back);
        if(!confirmed)return preview(daily?string(reinterpret_cast<const char*>(u8"花费 20 灵符兑换 1 个"))+label+reinterpret_cast<const char*>(u8"，每日限一次。"):
            string(bound?reinterpret_cast<const char*>(u8"消耗 20 个绑定精尘合成绑定"):reinterpret_cast<const char*>(u8"消耗 20 个非绑定精尘合成非绑定"))+label,nullptr);
        if(!gather(daily?90226:ids[index]+100,daily?20:DustCost,daily?-1:int(bound)))
            return fail(daily?reinterpret_cast<const char*>(u8"灵符不足。"):reinterpret_cast<const char*>(u8"同职业、同绑定类型的精尘不足 20 个。"));
        int slot=0;while(slot<m_con_sizes[CONSLOT_DEFAULT]&&GetItem(CONSLOT_DEFAULT,slot))++slot;
        if(slot>=m_con_sizes[CONSLOT_DEFAULT])return fail(reinterpret_cast<const char*>(u8"请先留出一个背包空格。"));
        auto* product=CItemMgr::GetInstance().GenerateItem(ids[index],1);
        if(!product)return fail(reinterpret_cast<const char*>(u8"精粹生成失败，材料已保留。"));
        if(bound||product->m_iteminfo.m_byBindType==BINDTYPE_BOP)product->m_iteminfo.m_byBindType=BINDTYPE_BINDED;
        if(AddItemToDefaultCon(product,CONSLOT_DEFAULT,slot,ITEMLOG_COMPOSE)!=errSuccess){
            CItemMgr::GetInstance().DestroyItem(product);return fail(reinterpret_cast<const char*>(u8"背包无法放入，材料已保留。"));
        }
        consume(ITEMLOG_COMPOSE);
        if(daily)r->SetVariable(DailyEssence,stamp);
        h.DoSaveRole(r,FALSE);
        return show(string(reinterpret_cast<const char*>(u8"获得 "))+label+reinterpret_cast<const char*>(u8" ×1")+back);
    }
    if(op<860101||op>860113)return fail(reinterpret_cast<const char*>(u8"请重新选择部位。"));
    const int slots[]={NES_BODY,NES_HEAD,NES_WAIST,NES_FOOT,NES_SHOULDER,NES_ARM,NES_BACK,NES_JADE,NES_FINGER_L,NES_FINGER_R,NES_NECK,NES_WRIST_L,NES_WRIST_R};
    const int slot=slots[op-860101];
    auto* item=GetItem(CONSLOT_EQUIPPED,slot);
    if(!item||!item->m_bAttrEffective)return fail(reinterpret_cast<const char*>(u8"请先穿戴该部位的有效装备。"));
    auto& v=item->m_iteminfo;
    if(confirmed&&std::memcmp(&old.snapshot,&v,sizeof(ItemInfo)))return fail(reinterpret_cast<const char*>(u8"装备已变化，请重新确认。"));
    auto* rule=Peng::Find(v.m_nTemplateID,v.m_byLevelupTimes);
    if(!rule)return fail(Peng::Find(v.m_nTemplateID,0)?reinterpret_cast<const char*>(u8"该装备已是最高级。"):reinterpret_cast<const char*>(u8"这件装备没有升级配方。"));
    if(!confirmed){
        string msg=string(rule->name)+" +"+to_string(rule->level)+reinterpret_cast<const char*>(u8" → +")+to_string(rule->level+1)+
            reinterpret_cast<const char*>(u8"<br>升级后加成 ")+rule->tip+"<br>"+rule->costName+" ×"+to_string(rule->qty)+
            reinterpret_cast<const char*>(u8"、特级装备碎片 ×")+to_string(rule->fragments)+reinterpret_cast<const char*>(u8"<br>金币 ")+to_string(rule->gold)+
            reinterpret_cast<const char*>(u8"，成功率 ")+to_string(rule->prob/100)+reinterpret_cast<const char*>(u8"%<br>失败消耗材料与金币，装备保留原等级。");
        return preview(msg,item);
    }
    if(!gather(rule->material,rule->qty,-1)||!gather(110011,rule->fragments,-1))return fail(reinterpret_cast<const char*>(u8"精粹或特级装备碎片不足。"));
    if(GetMoney(MONEYTYPE_02)<rule->gold||SubMoney(MONEYTYPE_02,rule->gold,MONEYLOG_EQUIP_LEVELUP,0)!=errSuccess)
        return fail(reinterpret_cast<const char*>(u8"金币不足。"));
    consume(ITEMLOG_EQUIP_LEVELUP);
    const bool success=g_Random(10000)<rule->prob;
    if(success){
        const auto refine=EquipmentRefineLevel(slot);
        item->OnUnEquip(r,refine,r->GetClass(),slot);
        ++v.m_byLevelupTimes;
        item->OnEquip(r,refine,r->GetClass(),slot);
        h.DoSendItemChange(r,item);
        h.DoSyncRolePow(r,r);
    }
    h.DoSaveRole(r,FALSE);
    return show(string(success?reinterpret_cast<const char*>(u8"装备升级成功！"):reinterpret_cast<const char*>(u8"升级失败，保留原等级。"))+rule->name+" +"+to_string(v.m_byLevelupTimes)+YouShu::option(op,reinterpret_cast<const char*>(u8"继续查看升级"))+back);
}


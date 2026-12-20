#include "item_bag.h"
#include "item_mgr.h"
#include "item.h"
#include <map>
#include "money_def.h"
#include "trade.h"
#include "scene_def.h"

namespace cqyh::bairi {
static int Service(CRole* role,CNpc* npc) {
    if (!npc || !npc->GetNpcData() || !role->GetScene() || role->GetScene()!=npc->GetScene()) return 0;
    const int scene=role->GetScene()->GetSceneTempID();
    if(scene!=102){
        const int id=npc->GetNpcData()->nTemplateID;
        return (scene==147||scene==143)&&(id==7001||id==6162)?id:0;
    }
    switch (int id=npc->GetNpcData()->nTemplateID; id) {
        case 6604: case 6252: case 7111: case 6809: case 7001:
        case 6307: case 6162: case 6717: case 6621: return id;
        default: return 0;
    }
}
static INT32 Talk(CRole* role,CNpc* npc,int op) {
    int id=Service(role,npc);
    if(!id || role->IsDead() || role->GetInteractNpc()!=npc->GetObjID())return errNpcNotFound;
    if(role->IsLoading()||role->GetMoveState()==CMS_STALL||role->GetTrade()->IsTrading())return errItemCannotUse;
    int check=role->CanInteract(npc);
    if(check!=errSuccess)return check;
    auto say=[&](const char8_t* page)->INT32{
        return CCliMessageHandler::GetInstance().DoOpenDialog(role,npc->GetObjID(),
            reinterpret_cast<const char*>(page))?errSuccess:errUnknownError;
    };
    auto* bag=role->GetItemBag();
    if(id==7001){
#include "ws_carve_menu.inc"
    }
    if(op>=841000)return errNpcNotFound;
    if(!op){
        switch(id){
        case 6604:return say(u8"这一带的野外不太安宁，如果阁下想去远些的地方，不妨找我护送一程，保你一路平安。<#SO:874001>前往比奇省（1000金币）<#SO/><#SO:874002>前往盟重省（1000金币）<#SO/>");
        case 6252:return say(u8"可以使用屠魔令兑换随机首饰和角色经验。<#SO:874010>兑换沃玛首饰<#SO/><#SO:874020>兑换祖玛首饰<#SO/><#SO:874030>兑换角色经验<#SO/>");
        case 7111:return say(u8"我这里贩卖疗伤药包，各位勇士们尽管征战玛法大陆吧！<br>另外我这里还可以回收之前的福利还丹。<#SO:874040>兑换疗伤药（灵符）<#SO/><#SO:874050>兑换疗伤药（战将/至尊专属，金币）<#SO/><#SO:874070>回收福利还丹<#SO/>");
        case 6809:return say(u8"我尝得一佳人，奈何此地战乱，终日不可相见，你若撞见一个叫淑芬的女子，便帮我…罢了，我寄愁心与剑戟，剑戟有了这魂，便可心意相通，但只有高阶武器才能进行铸魂，铸魂成功的武器，便亡不离身。<#SO:874060>武器升级<#SO/><#SO:874061>武器精粹兑换<#SO/><#UI:BindSoul>灵魂绑定<#UI/><#UI:EquipUpgdNhrt3>武器升级传承<#UI/>");

        case 6307:return say(u8"<#D>抓最凶的通缉犯，赚最多的钱！<#D/><#UI:WantedViewListPanel>查看悬赏通缉<#UI/>");
        case 6162:return say(u8"<#D>只对改变的部位收费。发型、发色、脸型各100万金币，特殊发型800万金币。<br>小退生效。<#D/><#UI:OpenModifyFace>我要易容<#UI/>");
        case 6717:return say(u8"<#D>很多人都不明白，医者既然知道如何救人，定然知道如何杀人。<#D/><#UI:Shop>药店<#UI/>");
        case 6621:return say(u8"原住民勇往直前！");
        }
    }
    if(id==6809 && op>=61 && op<=63){
        // Client StringMap 667215-217, 667667, 710331, 700622, 710337.
        // Only the explicitly selected first inventory slot is eligible.
        struct Recipe { int input,output,amount;const char8_t *name,*essence; };
        static constexpr Recipe recipes[]={
            {99900022,111058,10,u8"井中月",u8"圣战"},{99900025,111058,500,u8"裁决之杖",u8"圣战"},
            {99900023,111059,10,u8"血饮",u8"法神"},{99900028,111059,100,u8"骨玉权杖",u8"法神"},
            {99900024,111060,10,u8"无极棍",u8"天尊"},{99900027,111060,100,u8"龙纹剑",u8"天尊"},
            {99900055,111078,10,u8"赤影",u8"影刺"},{99900056,111078,500,u8"龙爪手",u8"影刺"},
            {99900076,111091,10,u8"沉锋",u8"箭灵"},{99900077,111091,500,u8"猎首",u8"箭灵"},
            {99900105,111301,10,u8"青虹",u8"龙枪"},{99900106,111301,500,u8"虎咆",u8"龙枪"},
            {99900205,111401,10,u8"明心",u8"妖师"},{99900206,111401,500,u8"龙翼",u8"妖师"}
        };
        struct Confirmation { UINT32 session,npc,until;ItemInfo item; };
        static std::map<UINT32,Confirmation> confirmations;
        const auto uid=role->GetObjID();
        const auto now=UINT32(CGameWorld::GetInstance().GetGameTime());
        auto quote=confirmations.extract(uid);
        if(op==61)return say(u8"请将准备消耗的武器放在背包第一格，再查看兑换结果。<br>井中月、血饮、无极棍、赤影、沉锋、青虹、明心：100万金币兑换10个。<br>骨玉权杖、龙纹剑：1000万金币兑换100个。<br>裁决之杖、龙爪手、猎首、虎咆、龙翼：5000万金币兑换500个。<#SO:874062>查看第一格兑换结果<#SO/>");
        Item* source=bag->GetItem(CONSLOT_DEFAULT,0);
        if(!source || !source->m_pTemplate)return say(u8"请将需要兑换的武器放在背包第一格。");
        const auto& info=source->m_iteminfo;
        const Recipe* choice=nullptr;
        for(const auto& row:recipes)if(row.input==info.m_nTemplateID){choice=&row;break;}
        if(!choice)return say(u8"背包第一格的物品不在武器精粹兑换清单内。");
        if(info.m_Exclusive)return say(u8"专属装备不能用于兑换。");
        for(auto stone:info.m_nSoulID)if(stone)return say(u8"请先取下镶嵌的灵石。");
        const int fee=choice->amount*100000;
        const bool bound=info.m_byBindType==BINDTYPE_BINDED||info.m_byBindType==BINDTYPE_BOP;
        if(op==62){
            for(auto it=confirmations.begin();it!=confirmations.end();)
                if(it->second.until<=now)it=confirmations.erase(it);else ++it;
            confirmations[uid]={role->GetSessionID(),npc->GetObjID(),now+30,info};
            char message[512]{};
            snprintf(message,sizeof(message),reinterpret_cast<const char*>(u8"将永久消耗第一格的%s（含强化与铭文）及%d万金币，获得%d个%s%s武器精粹。请核对后在30秒内确认。<#SO:874063>确认兑换<#SO/><#SO:874061>取消<#SO/>"),
                reinterpret_cast<const char*>(choice->name),fee/10000,choice->amount,
                reinterpret_cast<const char*>(bound?u8"绑定":u8"非绑定"),reinterpret_cast<const char*>(choice->essence));
            return CCliMessageHandler::GetInstance().DoOpenDialog(role,npc->GetObjID(),message)?errSuccess:errUnknownError;
        }
        if(!quote||quote.mapped().session!=role->GetSessionID()||quote.mapped().npc!=npc->GetObjID()||
            quote.mapped().until<=now||std::memcmp(&info,&quote.mapped().item,sizeof(info))!=0)
            return say(u8"物品已变动或确认已失效，请重新选择。");
        if(bag->GetMoney(MONEYTYPE_02)<fee)return say(u8"金币不足。");
        UINT8 sizes[CONSLOT_COUNT]{};bag->GetContainerSizes(sizes);
        int slot=1;while(slot<sizes[CONSLOT_DEFAULT]&&bag->GetItem(CONSLOT_DEFAULT,slot))++slot;
        if(slot>=sizes[CONSLOT_DEFAULT])return say(u8"请保留一个空背包格。");
        auto* item=CItemMgr::GetInstance().GenerateItem(choice->output,choice->amount);
        if(!item)return say(u8"暂时无法生成精粹，材料已保留。");
        if(bound)item->m_iteminfo.m_byBindType=BINDTYPE_BINDED;
        if(bag->AddItemToDefaultCon(item,CONSLOT_DEFAULT,UINT8(slot),ITEMLOG_EXCHANGE)!=errSuccess){
            CItemMgr::GetInstance().DestroyItem(item);
            return say(u8"精粹无法放入背包，材料已保留。");
        }
        const bool paid=bag->SubMoney(MONEYTYPE_02,fee,MONEYLOG_EXCHANGE,id)==errSuccess;
        if(!paid||bag->DeleteItemPos(CONSLOT_DEFAULT,0,1,ITEMLOG_EXCHANGE,id)!=errSuccess){
            LOG_CHECK_ERROR(bag->DeleteItemPos(CONSLOT_DEFAULT,UINT8(slot),INT16(choice->amount),ITEMLOG_EXCHANGE,id)==errSuccess);
            if(paid)LOG_CHECK_ERROR(bag->AddMoney(MONEYTYPE_02,fee,MONEYLOG_EXCHANGE,id)==errSuccess);
            return say(u8"兑换失败，武器已保留。");
        }
        bag->CheckWeight();CCliMessageHandler::GetInstance().DoSaveRole(role,FALSE);
        return say(u8"武器精粹已放入背包。");
    }
    if(id==6809 && op==60)return say(u8"只有祖玛档及以上的武器才可武器铸魂，武器铸魂将消耗铸魂精粹和金币。<#UI:WepnUpgradeAgain>武器铸魂<#UI/>");
    if(id==6604 && (op==1||op==2)){
        if(bag->GetMoney(MONEYTYPE_02)<1000)return say(u8"金币不足，护送需要1000金币。");
        int x=op==1?62700:39100,y=op==1?47900:55300,z=op==1?43776:6144;
        ConvertCoordO2N(x,y,z);
        if(!CGameWorld::GetInstance().JumpTo(role,op==1?143:147,0,x*POINT_PER_CM,y*POINT_PER_CM,z*POINT_PER_CM,role->GetFaceDirection()))
            return say(u8"暂时无法前往，请稍后再试。");
        bag->SubMoney(MONEYTYPE_02,1000,MONEYLOG_TELEPORT_PLATFORM,0);
        return errSuccess;
    }
    auto exchange=[&](int currency,int cost,int item,int count)->INT32{
        if(bag->GetFreeSlots(CONSLOT_DEFAULT)<unsigned(item==90226?1:count))return say(u8"背包空间不足。");
        if(currency && bag->GetItemCount(currency)<cost)return say(currency==91127?u8"屠魔令不足。":u8"灵符不足。");
        if(!currency && bag->GetMoney(MONEYTYPE_02)<cost)return say(u8"金币不足。");
        if(bag->AddItem(item,count,ITEMLOG_EXCHANGE,id,FALSE)!=errSuccess)return say(u8"无法放入背包，未扣费。");
        if(currency){
            if(bag->DeleteItemId(currency,INT16(cost),ITEMLOG_EXCHANGE,FALSE,id)!=errSuccess){
                bag->DeleteItemId(item,INT16(count),ITEMLOG_EXCHANGE,FALSE,id);
                return say(u8"材料扣除失败，兑换已取消。");
            }
        }else if(bag->SubMoney(MONEYTYPE_02,cost,MONEYLOG_EXCHANGE,0)!=errSuccess){
            LOG_CHECK_ERROR(bag->DeleteItemId(item,INT16(count),ITEMLOG_EXCHANGE,FALSE,id)==errSuccess);
            return say(u8"金币扣除失败，兑换已取消。");
        }
        CCliMessageHandler::GetInstance().DoSaveRole(role,FALSE);
        return say(u8"兑换成功，请查收。");
    };
    if(id==7111){
        if(op==70){
            if(!bag->GetItemCount(90230)&&!bag->GetItemCount(90232)&&!bag->GetItemCount(90231)&&!bag->GetItemCount(90233))
                return say(u8"找不到身上的福利还丹，请确认背包里是否有福利还丹！");
            return say(u8"请确认每次回收一枚。<#SO:874071>福利还丹兑换20张灵符<#SO/><#SO:874072>高级福利还丹兑换200张灵符<#SO/><#SO:874073>福利还丹（大）兑换20张灵符<#SO/><#SO:874074>高级福利还丹（大）兑换200张灵符<#SO/>");
        }
        if(op>=71&&op<=74){
            const int token=90230+(op>=73)+((op%2==0)?2:0);
            if(!bag->GetItemCount(token))return say(u8"缺少所选福利还丹。");
            return exchange(token,1,90226,(op%2)?20:200);
        }
        if(op==40)return say(u8"2张灵符可以兑换3组疗伤药包。<#SO:874041>确认兑换<#SO/>");
        if(op==41)return exchange(90226,2,413,3);
        if(op==50)return say(u8"玛法战将/至尊玩家可以用金币兑换疗伤！<#SO:874051>兑换1捆疗伤药（5万金币）<#SO/>");
        if(op==51){
            const auto& card=role->GetWsPrivilege().State();
            if(!card.Active(CGameWorld::GetInstance().GetGameTime()) || (card.Current()!=5 && card.Current()!=cqyh::privilege::kSupremeType))
                return say(u8"仅限有效期内的玛法战将或玛法至尊。");
            return exchange(0,50000,413,1);
        }
    }
    if(id==6252){
        static constexpr int woma[]={99920016,99920020,99920021,99920044,99920073,99930018,99930017,99930014,99930048,99930074,99940020,99940011,99940015,99940037,99940072};
        static constexpr int zuma[]={99920017,99920018,99920019,99920045,99920074,99920084,99930019,99930020,99930021,99930049,99930075,99930085,99940012,99940021,99940016,99940010,99940038,99940073,99940083};
        if(op==10)return say(u8"消耗75个屠魔令随机兑换一件沃玛首饰。<#SO:874011>确认兑换<#SO/>");
        if(op==20)return say(u8"消耗650个屠魔令随机兑换一件祖玛首饰。<#SO:874021>确认兑换<#SO/>");
        if(op==11)return exchange(91127,75,woma[g_Random(_countof(woma))],1);
        if(op==21)return exchange(91127,650,zuma[g_Random(_countof(zuma))],1);
        if(op==30)return say(u8"每天最多兑换500次，每个屠魔令兑换1500经验。<#SO:874031>使用1个<#SO/><#SO:874032>使用10个<#SO/><#SO:874033>使用100个<#SO/>");
        if(op>=31&&op<=33){
            auto& world=CGameWorld::GetInstance();
            int day=int((INT64(world.GetGameTime())+world.GetTimeZone())/86400);
            int v=role->GetVariable(1898),used=v/1000==day?v%1000:0;
            int cost=op==31?1:op==32?10:100;
            if(used+cost>500)return say(u8"今日兑换次数不足。");
            if(bag->GetItemCount(91127)<cost||bag->DeleteItemId(91127,INT16(cost),ITEMLOG_EXCHANGE,FALSE,id)!=errSuccess)return say(u8"屠魔令不足。");
            if(role->AddExp(cost*1500,FALSE,FALSE)<=0){
                if(bag->AddItem(91127,cost,ITEMLOG_EXCHANGE,id,TRUE)!=errSuccess)
                    return say(u8"经验兑换失败，请联系管理员核对屠魔令。");
                return say(u8"当前无法获得经验，屠魔令已退回。");
            }
            role->SetVariable(1898,day*1000+used+cost);
            return say(u8"兑换成功。");
        }
    }
    return errNpcNotFound;
}
}

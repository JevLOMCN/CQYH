#include "stdafx.h"
#include "item_bag.h"
#include "item.h"
#include "ws_wushuang_npc.h"
#include "ws_wushuang_materials.h"
#include "role.h"
#include "npc.h"
#include "npc_data.h"
#include "quest_list.h"
#include "quest_data.h"
#include "item_bag.h"
#include "message_handler.h"
#include <string>

// The main WP runtime owns all energy/skill/persistence state. The only unlock
// evidence here is the existing normal one-time completion bitmap for2008.
namespace cqyh::wushuang { void Refresh(CRole* role); }
namespace cqyh::wushuang_npc {
namespace {
constexpr int FirstQuest=2006,LastQuest=2008;
constexpr int AcceptBase=861000,CompleteBase=862000,Help=863000,Root=863001,Recipes=863002,Stone=863003,StoneConfirm=863004,ComposeBase=864000;
constexpr int Formulas[]={140206,140207,140208,140209,140210,90697401,90697402};
constexpr const char8_t* FormulaNames[]={u8"100篇天地协力残篇+10W金币→天地协力",u8"100篇不灭星胄残篇+10W金币→不灭星胄",u8"100篇化相真如残篇+10W金币→化相真如",u8"100篇星铸龙躯残篇+10W金币→星铸龙躯",u8"100篇龙魂灌体残篇+10W金币→龙魂灌体",u8"3散乱无量简+5W金币→1完整无量简",u8"3完整无量简+15W金币→1凝练无量简"};
const char* U(const char8_t* text){return reinterpret_cast<const char*>(text);}
int Map(int id){return id==6407?156:(id==9674||id==6792)?147:0;}
int Guard(CRole* role,CNpc* npc){
    if(!role||!npc||!npc->GetNpcData()||!Map(npc->GetNpcData()->nTemplateID))return errNpcNotFound;
    if(!role->GetScene()||role->GetScene()!=npc->GetScene()||role->GetSceneTempID()!=Map(npc->GetNpcData()->nTemplateID))return errQuestZone;
    return role->CanInteract(npc);
}
bool Open(CRole* role,CNpc* npc,const std::string& text){return CCliMessageHandler::GetInstance().DoOpenDialog(role,npc->GetObjID(),text.c_str())!=FALSE;}
void Option(std::string& text,int id,const std::string& name){text+="<#SO:"+std::to_string(id)+">"+name+"<#SO/>";}
void Desc(std::string& text,int id){
    switch(id){
    case 2006:text+=U(u8"<#D>前往沃玛寺庙三层，找到中央的石柱，凭吊古往今逝去的故友。<#D/>");break;
    case 2007:text+=U(u8"<#D>携带奇石碎片，前往盟重城外书店，寻找史万千。<#D/>");break;
    case 2008:text+=U(u8"<#D>回返盟重城内，将星倌密卷交付于古往今。<#D/>");break;
    }
}
bool Page(CRole* role,CNpc* npc,int page){
    std::string text;
    if(page==Recipes){
        text+=U(u8"<#D>无双残篇可合成对应战技书；无量简可按以下配方凝合。<#D/>");
        for(int i=0;i<7;++i)Option(text,ComposeBase+i,U(FormulaNames[i]));
    }else{
        text+=U(u8"<#D>三十级拜访古往今，凭吊英魂、辨识奇石、研习星倌密卷后，可开启无双战技。每种战技分别修习，同时只能激活一种。<#D/><#D>世界掉落、无相秘境特殊词缀和破魔秘境可获得残篇；活跃礼包和相关秘境可获得无量简。临界等级突破需对应技能书和星辰石，成功后无双之力上限增加5点。具体消耗与经验以战技面板为准。<#D/>");
    }
    Option(text,Root,U(u8"返回"));return Open(role,npc,text);
}
}
bool Handles(CRole* role,CNpc* npc){
    if(!role||!npc||!npc->GetNpcData())return false;
    const int id=npc->GetNpcData()->nTemplateID;
    if(id==9674||id==6407)return true;
    // The bookseller retains his ordinary shop/other NPC behavior whenever
    // the player is not currently at this specific step of the WP guide.
    return id==6792&&(role->GetQuestList().GetAcceptedQuest(2007)||
        (role->GetQuestList().IsQuestCompleted(2007)&&!role->GetQuestList().IsQuestCompleted(2008)));
}
bool Interact(CRole* role,CNpc* npc){
    const int allowed=Guard(role,npc);if(allowed!=errSuccess){if(role)role->ErrorCodeNotify(allowed,0,0);return false;}
    const int id=npc->GetNpcData()->nTemplateID;auto& quests=role->GetQuestList();std::string text;bool offered=false;
    for(int q=FirstQuest;q<=LastQuest;++q){
        const auto* data=CDataManager<QUEST_DATA>::GetInstance().GetData(q);if(!data||quests.IsQuestCompleted(q))continue;
        const bool accepted=quests.GetAcceptedQuest(q)!=nullptr;
        if(accepted&&data->nFinishNpc==id){Desc(text,q);Option(text,CompleteBase+q-FirstQuest,std::string(U(u8"交付任务："))+data->szName);offered=true;}
        else if(!accepted&&data->nStartNpcID==id&&quests.CanAccept(data,qatNpc,static_cast<INT32>(npc->GetObjID()))==errSuccess){Desc(text,q);Option(text,AcceptBase+q-FirstQuest,std::string(U(u8"接取任务："))+data->szName);offered=true;}
    }
    if(id==6792)text+=U(u8"<#UI:Shop>购买书籍<#UI/>");
    if(id==9674){
        if(role->GetLevel()<30)text+=U(u8"<#D>达到30级后，可前来探寻无双之力。<#D/>");
        else if(quests.IsQuestCompleted(2008))text+=U(u8"<#D>你已开启无双战技，可使用战技书学习，在战技面板修习与突破。<#D/>");
        else if(!offered)text+=U(u8"<#D>请按天下无双任务的指引，继续凭吊英魂与探寻星辰之力。<#D/>");
        if(quests.IsQuestCompleted(2008))Option(text,Recipes,U(u8"合成无双战技书与无量简"));
        if(quests.IsQuestCompleted(2008)&&cqyh::wushuang_materials::StonePrice()>0)Option(text,Stone,std::string(U(u8"兑换1颗星辰石（"))+std::to_string(cqyh::wushuang_materials::StonePrice())+U(u8"金币）"));
        Option(text,Help,U(u8"无双战技修习说明"));
    }
    return Open(role,npc,text);
}
bool Select(CRole* role,CNpc* npc,int option,int& result){
    const bool accept=option>=AcceptBase&&option<AcceptBase+3,complete=option>=CompleteBase&&option<CompleteBase+3;
    const bool compose=option>=ComposeBase&&option<ComposeBase+7;
    if(!accept&&!complete&&!compose&&option!=Help&&option!=Root&&option!=Recipes&&option!=Stone&&option!=StoneConfirm)return false;
    result=Guard(role,npc);if(result!=errSuccess)return true;
    const int npcID=npc->GetNpcData()->nTemplateID;auto& quests=role->GetQuestList();
    if(option==Stone||option==StoneConfirm){
        if(npcID!=9674){result=errQuestZone;return true;}
        if(!quests.IsQuestCompleted(2008)){result=errQuestNotCompletePreQuest;return true;}
        const int price=cqyh::wushuang_materials::StonePrice();if(price<=0){result=errItemCannotUse;return true;}
        if(option==Stone){std::string text=std::string(U(u8"<#D>确认消耗"))+std::to_string(price)+U(u8"金币兑换1颗星辰石？<#D/>");Option(text,StoneConfirm,U(u8"确认兑换"));Option(text,Root,U(u8"返回"));result=Open(role,npc,text)?errSuccess:errQuestUnknownError;}
        else{result=role->GetItemBag()->WsWushuangStone(price);if(result==errSuccess)CCliMessageHandler::GetInstance().DoSaveRole(role,FALSE);Interact(role,npc);}return true;
    }
    if(compose||option==Recipes||option==Help){
        if(npcID!=9674){result=errQuestZone;return true;}
        if(compose||option==Recipes){
            if(!quests.IsQuestCompleted(2008)){result=errQuestNotCompletePreQuest;return true;}
            if(compose){result=role->GetItemBag()->Compose(Formulas[option-ComposeBase]);if(result==errSuccess)CCliMessageHandler::GetInstance().DoSaveRole(role,FALSE);Page(role,npc,Recipes);return true;}
        }
        result=Page(role,npc,option)?errSuccess:errQuestUnknownError;return true;
    }
    if(option==Root){result=Interact(role,npc)?errSuccess:errQuestUnknownError;return true;}
    const int id=FirstQuest+option-(complete?CompleteBase:AcceptBase);const auto* data=CDataManager<QUEST_DATA>::GetInstance().GetData(id);
    if(!data){result=errQuestUnknownError;return true;}
    if(complete){
        if(data->nFinishNpc!=npcID){result=errQuestZone;return true;}
        result=quests.CanComplete(id);if(result==errSuccess)result=quests.Complete(id,0);
    }else{
        if(data->nStartNpcID!=npcID){result=errQuestZone;return true;}
        result=quests.CanAccept(data,qatNpc,static_cast<INT32>(npc->GetObjID()));if(result==errSuccess)result=quests.Accept(id);
    }
    if(result==errSuccess){
        if(complete)CCliMessageHandler::GetInstance().DoDLCompleteQuest(role,id);
        if(complete&&id==2008)cqyh::wushuang::Refresh(role);
        CCliMessageHandler::GetInstance().DoSaveRole(role,FALSE);
    }
    Interact(role,npc);return true;
}
}

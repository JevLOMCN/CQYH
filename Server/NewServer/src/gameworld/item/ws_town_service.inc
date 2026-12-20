#include "ws_carve_catalog.h"
INT32 CItemBag::WsTownService(int message,int slot,int material,int value){
    CRole* role=m_pOwner;
    if(!role||!role->GetScene()||role->IsLoading()||role->IsDead()||role->GetMoveState()==CMS_STALL||role->GetTrade()->IsTrading())return errItemCannotUse;
    const int map=role->GetScene()->GetSceneTempID();
    CNpc* npc=CGameWorld::GetInstance().FindNpc(role->GetInteractNpc());
    if((map!=147&&map!=102&&map!=143)||!npc||!npc->GetNpcData()||npc->GetScene()!=role->GetScene()||
       npc->GetNpcData()->nTemplateID!=(message==209?6162:7001)||role->CanInteract(npc)!=errSuccess)return errNpcNotFound;
    auto& h=CCliMessageHandler::GetInstance();
    const int job=role->GetClass();
    if(message==209){
        const int hair=slot,color=material,face=value;
        if(job<0||job>6||hair<0||hair>(job==clsSpear?12:15)||color<0||color>7||face<0||face>7)return errItemCannotUse;
        bool premium=false;
        switch(job){
        case clsWarrior:premium=hair>=12&&hair<=14;break;
        case clsMage:case clsTaoist:premium=hair>=12;break;
        case clsRogue:premium=hair==13||hair==14;break;
        case clsArcher:premium=hair==12||hair==13;break;
        case clsSpear:premium=hair==10||hair==11||(hair==12&&role->GetSex()==1);break;
        }
        const int cost=1000000*((hair==role->GetHairType()?0:(premium?8:1))+(color!=role->GetHairColor())+(face!=role->GetFaceType()));
        if(cost){
            if(GetMoney(MONEYTYPE_02)<cost)return errItemNotEnoughMoneytype02;
            const int rc=SubMoney(MONEYTYPE_02,cost,MONEYLOG_SCRIPT,0);
            if(rc!=errSuccess)return rc;
            role->SetWsLook(UINT8(hair),UINT8(color),UINT8(face));
            h.DoSaveRole(role,FALSE);
        }
        h.DoSyncRoleData(role,role,0);
        return errSuccess;
    }
    if(message!=102||(slot!=NES_NECK&&slot!=NES_SHOULDER&&slot!=NES_HONOR&&slot!=NES_JADE))return errItemInvalidPos;
    const int stones[]={21001,21002,21004,21005,21003,21006,21007};
    if(job<0||job>=7||material!=stones[job]||!WsCarve::Allows(job,value))return errItemCannotUse;
    auto* item=GetItem(CONSLOT_EQUIPPED,slot);
    if(!item||!item->m_bAttrEffective||!std::binary_search(std::begin(WsCarve::Gear),std::end(WsCarve::Gear),item->m_iteminfo.m_nTemplateID))return errItemUnsatisfied;
    const auto* rune=CDataManager<RUNE_DATA>::GetInstance().GetData(value);
    if(!rune||rune->nRuneID!=value||item->m_iteminfo.m_wRune[0]==value)return errItemCannotUse;
    auto* spell=CSpellConfig::GetInstance().FindSpellTemplate(rune->nSpellID,0,rune->nRuneSlot);
    if(!spell||!(spell->GetAttr(satClass)&GetClassSpellMask(job)))return errRuneEquipClassError;
    for(int i=0;i<NES_EQUIPMENT_TOTAL;++i){
        auto* other=GetItem(CONSLOT_EQUIPPED,i);
        if(other&&other!=item&&(other->m_iteminfo.m_wRune[0]==value||other->m_iteminfo.m_wRune[1]==value))return errItemCannotUse;
    }
    int rc=WsWushuangSpend(90226,1000,material,slot==NES_HONOR?10:5);
    if(rc!=errSuccess)return rc;
    const auto refine=slot<NES_TOTAL?EquipmentRefineLevel(slot):0;
    item->OnUnEquip(role,refine,job,slot);
    item->m_iteminfo.m_wRune[0]=UINT16(value);
    item->OnEquip(role,refine,job,slot);
    h.DoSendItemChange(role,item);
    h.DoSyncRolePow(role,role);
    h.DoSaveRole(role,FALSE);
    return errSuccess;
}

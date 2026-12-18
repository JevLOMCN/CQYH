#include "ws_weapon_upgrade_points.h"
#include "stdafx.h"
#include "item.h"
#include "ws_peng_rules.h"
#include "ws_rune_presets.h"
#include "ws_bicheng_policy.h"
#include "character.h"
#include "modifier_tree.h"
#include "modifier_file_def.h"
#include "char_modifier.h"
#include "soul_data.h"
#include "refine_data.h"
#include "attribute_data.h"
#include "set_data.h"
#include "rune_data.h"
#include "id_def.h"
#include "role.h"
#include "spell_set.h"
#include "aura_instance.h"
#include "ws_equipped_skill.inc"
#include "hero.h"

#include <cstdlib>
#include <cstring>
namespace {
void TraceEquipmentPhase(CCharacter* character,const Item* item,const EQUIP_DATA* data,const char* phase,UINT16 refine) {
    const char* mode=std::getenv("CQYH_EQUIPMENT_TRACE");
    if(!mode||std::strcmp(mode,"owned")||!character||character->GetObjType()!=otRole)return;
    const char* user=static_cast<CRole*>(character)->GetUserName();
    if(!user||std::strncmp(user,"wsflow_",7))return;
    INF("EquipmentPhase role=%u item=%d phase=%s phy=%d/%d stab=%d/%d arch=%d/%d mag=%d/%d refine=%u weather=%d special=%d set=%d random=%u,%u,%u,%u upgrade=%u,%u,%u",
        character->GetObjID(),data->m_nTemplateID,phase,character->GetAttr(catPhyAtk),character->GetAttr(catMaxPhyAtk),
        character->GetAttr(catStabAtk),character->GetAttr(catMaxStabAtk),character->GetAttr(catArcheryAtk),character->GetAttr(catMaxArcheryAtk),
        character->GetAttr(catMagAtk),character->GetAttr(catMaxMagAtk),unsigned(refine),data->m_nWeatherAttrID,data->m_nSpecialAttrID,data->m_SetData?1:0,
        unsigned(item->m_iteminfo.m_wRandomAttrID[0]),unsigned(item->m_iteminfo.m_wRandomAttrID[1]),unsigned(item->m_iteminfo.m_wRandomAttrID[2]),unsigned(item->m_iteminfo.m_wRandomAttrID[3]),
        unsigned(item->m_iteminfo.m_byLevelupPhyPoint),unsigned(item->m_iteminfo.m_byLevelupMagPoint),unsigned(item->m_iteminfo.m_byLevelupTaoPoint));
    if(std::strcmp(phase,"begin")==0)
        for(int i=0;i<FixAttrTableSize;++i)if(data->m_nFixAttr[i])
            INF("EquipmentFixed role=%u item=%d index=%d attr=%d value=%d",character->GetObjID(),data->m_nTemplateID,i,FixAttrTable[i],data->m_nFixAttr[i]);
}
}

Item::Item()
{
    m_pTemplate = NULL;
    memset(&m_iteminfo, 0, sizeof(ItemInfo));
    m_bAttrEffective = FALSE;
};

Item::~Item()
{
}

void Item::SetPos(UINT8 conslot, UINT8 itemslot)
{
    m_iteminfo.m_byConSlot = conslot;
    m_iteminfo.m_byItemSlot = itemslot;
}

void Item::OnEquip(CCharacter* c, UINT16 refine, UINT8 cls, UINT8 slot)
{
    const EQUIP_DATA* equip_data = NULL;
    LOG_PROCESS_ERROR(m_pTemplate->m_byType == ITEMTYPE_EQUIP);
    LOG_PROCESS_ERROR(!m_bAttrEffective);

    equip_data = (const EQUIP_DATA*)m_pTemplate;

    c->SetPendingItem(this);
    c->SetPendingItemSlot(slot);

    TraceEquipmentPhase(c,this,equip_data,"begin",refine);

    //Base attributes
    for (INT32 i = 0; i < equip_data->m_nNodeCount; i++)
    {
        CModifierTree::GetInstance().ApplyExtraNode(equip_data->m_nNodeIDs[i], c, NULL);
    }

    TraceEquipmentPhase(c,this,equip_data,"base",refine);

    //Weather attributes
    if (equip_data->m_pWeatherAttrData)
    {
        CModifierTree::GetInstance().ApplyExtraNode(equip_data->m_pWeatherAttrData->m_nNodeID, c, NULL);
    }

    //Special skills
    if (equip_data->m_pSpecialAttrData)
    {
        CModifierTree::GetInstance().ApplyExtraNode(equip_data->m_pSpecialAttrData->m_nNodeID, c, NULL);
    }
    if (c->GetObjType()==otRole)
    {
        const int spell=WsEquippedSkill(equip_data->m_nTemplateID);
        if (spell) static_cast<CRole*>(c)->AddItemSpell(this,spell,0);
    }

    //Random attributes
    for (INT32 i = 0; i < MAX_RANDOM_ATTR_COUNT + 1; i++)
    {
        if (m_iteminfo.GetRandomAttribute(i))
        {
            const ATTRIBUTE_DATA* attr_data = CDataManager<ATTRIBUTE_DATA>::GetInstance().GetData(m_iteminfo.GetRandomAttribute(i));
            LOG_PROCESS_ERROR(attr_data);
            CModifierTree::GetInstance().ApplyExtraNode(attr_data->m_nNodeID, c, NULL);
        }
    }

    //Soul fusion attributes
    for (INT32 i = 0; i < MAX_SOCKET_COUNT; i++)
    {
        if (m_iteminfo.m_nSoulID[i])
        {
            const SOUL_DATA* soul_data = CDataManager<SOUL_DATA>::GetInstance().GetData(m_iteminfo.m_nSoulID[i]);
            LOG_PROCESS_ERROR(soul_data && soul_data->m_pAttrData);
            CModifierTree::GetInstance().ApplyExtraNode(soul_data->m_pAttrData->m_nNodeID, c, NULL);
        }
    }

    //Enhancement attributes
    if (c->GetObjType() == otRole)
    {
        if (refine > 0)
        {
            const REFINE_ATTR_DATA* refine_attr_data = CDataManager<REFINE_ATTR_DATA>::GetInstance().GetData(REFINE_ATTR_DATA::MakeKey(refine, cls, slot));
            LOG_PROCESS_ERROR(refine_attr_data);

            for (INT32 i = 0; i < refine_attr_data->m_nNodeCount; i++)
                CModifierTree::GetInstance().ApplyExtraNode(refine_attr_data->m_pAttrData[i]->m_nNodeID, c, NULL);
        }
    }

    //Set attributes
    if (equip_data->m_SetData && c->GetObjType() == otRole)
    {
        CRole* role = (CRole*)c;
        INT32 before = role->GetItemBag()->GetSetItemCountBefore(equip_data->m_SetData, 0, slot);
        INT32 after = role->GetItemBag()->GetSetItemCountAfter(equip_data->m_SetData);

        if (after > before)
        {
            //            DBG("Set %d Attr %d Apply", equip_data->m_SetData->m_nSetID, after);

            for (INT32 i = 0; i < MAX_SET_ATTR_COUNT; i++)
            {
                if (equip_data->m_SetData->m_nCount[i] == 0)
                    break;

                if (equip_data->m_SetData->m_nCount[i] == after)
                {
                    LOG_PROCESS_ERROR(equip_data->m_SetData->m_pAttrData[i]);
                    CModifierTree::GetInstance().ApplyExtraNode(equip_data->m_SetData->m_pAttrData[i]->m_nNodeID, c, NULL);
                }
            }
        }
    }

    //Soul forging attributes
    for (UINT32 i = 0; i < (cqyh::rune_presets::Tagged(m_iteminfo.m_wRune[4])?2u:MAX_RUNE_COUNT); i++)
    {
        if (m_iteminfo.m_wRune[i])
        {
            const RUNE_DATA* rune_data = CDataManager<RUNE_DATA>::GetInstance().GetData(m_iteminfo.m_wRune[i]);
            LOG_PROCESS_ERROR(rune_data);
            c->EquipRune(rune_data, this);
        }
    }

    //Luck value
    if (m_iteminfo.m_byLuck)
        c->GetAttrList().SetAttrBase(c, catLuck, m_iteminfo.m_byLuck);

    // Five independent attributes, including mixed-class upgrades.
    { const auto upgrade=cqyh::weapon_points::Get(m_iteminfo);
    const int upgradeAttrs[]={catMaxPhyAtk,catMaxMagAtk,catMaxTaoAtk,catMaxStabAtk,catMaxArcheryAtk};
    for(int i=0;i<5;++i)if(upgrade[i])c->GetAttrList().AddAttrA(c,upgradeAttrs[i],upgrade[i]); }
    if(m_iteminfo.m_byLevelupTimes)
        if(auto* step=Peng::Find(m_iteminfo.m_nTemplateID,int(m_iteminfo.m_byLevelupTimes)-1)){
            if(!step->wire)c->GetAttrList().AddAttrA(c,step->first,step->value);
            if(step->second)c->GetAttrList().AddAttrA(c,step->second,step->value2);
        }

    c->TrigEvent(meoOnEquipItem, NULL);

    TraceEquipmentPhase(c,this,equip_data,"complete",refine);
    m_bAttrEffective = TRUE;
Exit0:
    c->SetPendingItem(NULL);
    c->SetPendingItem(0);
    return;
}

void Item::OnUnEquip(CCharacter* c, UINT16 refine, UINT8 cls, UINT8 slot)
{
    const EQUIP_DATA* equip_data = NULL;
    LOG_PROCESS_ERROR(m_pTemplate->m_byType == ITEMTYPE_EQUIP);
    LOG_PROCESS_ERROR(m_bAttrEffective);

    equip_data = (const EQUIP_DATA*)m_pTemplate;

    c->SetPendingItem(this);
    c->SetPendingItemSlot(slot);

    c->TrigEvent(meoOnEquipItem, NULL);

    //Base attributes
    for (INT32 i = 0; i < equip_data->m_nNodeCount; i++)
    {
        CModifierTree::GetInstance().RollBackExtraNode(equip_data->m_nNodeIDs[i], c, NULL);
    }

    //Weather attributes
    if (equip_data->m_pWeatherAttrData)
    {
        CModifierTree::GetInstance().RollBackExtraNode(equip_data->m_pWeatherAttrData->m_nNodeID, c, NULL);
    }

    //Special skills
    if (equip_data->m_pSpecialAttrData)
    {
        CModifierTree::GetInstance().RollBackExtraNode(equip_data->m_pSpecialAttrData->m_nNodeID, c, NULL);
    }
    if (c->GetObjType()==otRole)
    {
        const int spell=WsEquippedSkill(equip_data->m_nTemplateID);
        if (spell) static_cast<CRole*>(c)->DelItemSpell(this,spell);
    }

    //Random attributes
    for (INT32 i = 0; i < MAX_RANDOM_ATTR_COUNT + 1; i++)
    {
        if (m_iteminfo.GetRandomAttribute(i))
        {
            const ATTRIBUTE_DATA* attr_data = CDataManager<ATTRIBUTE_DATA>::GetInstance().GetData(m_iteminfo.GetRandomAttribute(i));
            LOG_PROCESS_ERROR(attr_data);
            CModifierTree::GetInstance().RollBackExtraNode(attr_data->m_nNodeID, c, NULL);
        }
    }

    //Soul fusion attributes
    for (INT32 i = 0; i < MAX_SOCKET_COUNT; i++)
    {
        if (m_iteminfo.m_nSoulID[i])
        {
            const SOUL_DATA* soul_data = CDataManager<SOUL_DATA>::GetInstance().GetData(m_iteminfo.m_nSoulID[i]);
            LOG_PROCESS_ERROR(soul_data && soul_data->m_pAttrData);
            CModifierTree::GetInstance().RollBackExtraNode(soul_data->m_pAttrData->m_nNodeID, c, NULL);
        }
    }

    //Enhancement attributes
    if (c->GetObjType() == otRole)
    {
        if (refine > 0)
        {
            const REFINE_ATTR_DATA* refine_attr_data = CDataManager<REFINE_ATTR_DATA>::GetInstance().GetData(REFINE_ATTR_DATA::MakeKey(refine, cls, slot));
            LOG_PROCESS_ERROR(refine_attr_data);

            for (INT32 i = 0; i < refine_attr_data->m_nNodeCount; i++)
                CModifierTree::GetInstance().RollBackExtraNode(refine_attr_data->m_pAttrData[i]->m_nNodeID, c, NULL);
        }
    }

    //Set attributes
    if (equip_data->m_SetData && c->GetObjType() == otRole)
    {
        CRole* role = (CRole*)c;
        INT32 before = role->GetItemBag()->GetSetItemCountBefore(equip_data->m_SetData, m_pTemplate->m_nTemplateID, slot);
        INT32 after = role->GetItemBag()->GetSetItemCountAfter(equip_data->m_SetData);

        if (before > after)
        {
            //            DBG("Set %d Attr %d Rollback", equip_data->m_SetData->m_nSetID, before);

            for (INT32 i = 0; i < MAX_SET_ATTR_COUNT; i++)
            {
                if (equip_data->m_SetData->m_nCount[i] == 0)
                    break;

                if (equip_data->m_SetData->m_nCount[i] == before)
                {
                    LOG_PROCESS_ERROR(equip_data->m_SetData->m_pAttrData[i]);
                    CModifierTree::GetInstance().RollBackExtraNode(equip_data->m_SetData->m_pAttrData[i]->m_nNodeID, c, NULL);
                }
            }
        }
    }

    //Soul forging attributes
    for (UINT32 i = 0; i < (cqyh::rune_presets::Tagged(m_iteminfo.m_wRune[4])?2u:MAX_RUNE_COUNT); i++)
    {
        if (m_iteminfo.m_wRune[i])
        {
            const RUNE_DATA* rune_data = CDataManager<RUNE_DATA>::GetInstance().GetData(m_iteminfo.m_wRune[i]);
            LOG_PROCESS_ERROR(rune_data);
            c->UnEquipRune(rune_data, this);
        }
    }

// Direct GM overrides take precedence over the item node in GetRuneSlot.
    // Retire speed overrides with the old weapon, then remove only our orphan
    // auras. The incoming weapon will register its own passive and effects.
    if(slot==NES_MAIN_HAND && c->GetObjType()==otRole && cls==clsWarrior){
        auto* role=static_cast<CRole*>(c);
        const auto retire=[&](int spell,int rune,int first,int second,int third){
            auto* set=role->GetSpellBook().GetSpellSet(spell);
            if(set && set->GetActualRuneSlot()==rune)role->EquipRune(spell,0);
            if(set && set->GetRuneSlot()==rune)return;
            for(int id:{first,second,third}){
                if(!id)continue;
                auto* effect=role->GetFirstAura(id);
                if(effect && effect->GetCasterID()==role->GetObjID() && !effect->NeedRemove())
                    role->RemoveAura(effect,FALSE);
            }
        };
        retire(1031,3,10312,10313,10315);
        retire(1034,3,10344,10342,0);
        retire(1038,2,10381,10387,0);
    }

    //Luck value
    if (m_iteminfo.m_byLuck)
        c->GetAttrList().SetAttrBase(c, catLuck, 0);

    //Upgrade attributes
    { const auto upgrade=cqyh::weapon_points::Get(m_iteminfo);
    const int upgradeAttrs[]={catMaxPhyAtk,catMaxMagAtk,catMaxTaoAtk,catMaxStabAtk,catMaxArcheryAtk};
    for(int i=0;i<5;++i)if(upgrade[i])c->GetAttrList().AddAttrA(c,upgradeAttrs[i],-upgrade[i]); }
    if(m_iteminfo.m_byLevelupTimes)
        if(auto* step=Peng::Find(m_iteminfo.m_nTemplateID,int(m_iteminfo.m_byLevelupTimes)-1)){
            if(!step->wire)c->GetAttrList().AddAttrA(c,step->first,-step->value);
            if(step->second)c->GetAttrList().AddAttrA(c,step->second,-step->value2);
        }

    m_bAttrEffective = FALSE;
Exit0:
    c->SetPendingItem(NULL);
    c->SetPendingItem(0);

    return;
}

//Debug function
BOOL Item::SetAttribute(INT32 index, UINT16 attrid)
{
    LOG_PROCESS_ERROR(m_pTemplate->m_byType == ITEMTYPE_EQUIP);
    LOG_PROCESS_ERROR(!m_bAttrEffective);
    LOG_PROCESS_ERROR(index >= 0 && index <= MAX_RANDOM_ATTR_COUNT);
    LOG_PROCESS_ERROR(CDataManager<ATTRIBUTE_DATA>::GetInstance().GetData(attrid));

    m_iteminfo.SetRandomAttribute(index, attrid);

    return TRUE;

Exit0:
    return FALSE;
}

BOOL Item::SetSocketColor(INT32 index, UINT8 color)
{
    LOG_PROCESS_ERROR(m_pTemplate->m_byType == ITEMTYPE_EQUIP);
    LOG_PROCESS_ERROR(!m_bAttrEffective);
    LOG_PROCESS_ERROR(index < MAX_SOCKET_COUNT);
    LOG_PROCESS_ERROR(color < SOCKET_TYPE_COUNT);

    ((UINT8*)&m_iteminfo.m_dwSocketCombination)[index] = color;

    return TRUE;

Exit0:
    return FALSE;
}

BOOL Item::SetSoul(INT32 index, INT32 soulid)
{
    LOG_PROCESS_ERROR(m_pTemplate->m_byType == ITEMTYPE_EQUIP);
    LOG_PROCESS_ERROR(!m_bAttrEffective);
    LOG_PROCESS_ERROR(index < MAX_SOCKET_COUNT);
    LOG_PROCESS_ERROR(CDataManager<SOUL_DATA>::GetInstance().GetData(soulid));

    m_iteminfo.m_nSoulID[index] = soulid;

    return TRUE;

Exit0:
    return FALSE;
}

const char* GetSocketTypeName(UINT8 sockettype)
{
    switch (sockettype)
    {
        case SOCKET_NONE: return "N";
        case SOCKET_RED: return "R";
        case SOCKET_YELLOW: return "Y";
        case SOCKET_BLUE: return "B";
        case SOCKET_GREEN: return "G";
        case SOCKET_PURPLE: return "P";
        case SOCKET_COLORFUL: return "C";
        default: return "X";
    }
}

void ItemInfo::SaveString(char* buff, UINT32 bufflen) const
{
    UINT32 curlen = 0;
    memset(buff, 0, bufflen);
    static const INT32 templen = 128;
    char tempstr[templen];

    snprintf(tempstr, templen, "ver=%d", m_wFifthRandomAttrID ? 4 : 3);
    strncat(buff, tempstr, bufflen);

    snprintf(tempstr, templen, ",guid=%I64u", m_llGuid);
    strncat(buff, tempstr, bufflen);

    snprintf(tempstr, templen, ",templateid=%d", m_nTemplateID);
    strncat(buff, tempstr, bufflen);

    snprintf(tempstr, templen, ",dur=%d/%d", m_nCurDur, m_nMaxDur);
    strncat(buff, tempstr, bufflen);

    snprintf(tempstr, templen, ",bindtype=%d", m_byBindType);
    strncat(buff, tempstr, bufflen);

    if (m_byIdentified == 0)
    {
        snprintf(tempstr, templen, ",unidentified");
        strncat(buff, tempstr, bufflen);
    }

    if (m_wRandomAttrID[0])
    {
        const ATTRIBUTE_DATA* attrdata = CDataManager<ATTRIBUTE_DATA>::GetInstance().GetData(m_wRandomAttrID[0]);
        if (attrdata)
            snprintf(tempstr, templen, ",randomattr0=%d(%s)", m_wRandomAttrID[0], attrdata->m_szDesc);
        else
            snprintf(tempstr, templen, ",randomattr0=%d(%s)", m_wRandomAttrID[0]);
        strncat(buff, tempstr, bufflen);
    }

    if (m_wRandomAttrID[1])
    {
        const ATTRIBUTE_DATA* attrdata = CDataManager<ATTRIBUTE_DATA>::GetInstance().GetData(m_wRandomAttrID[1]);
        if (attrdata)
            snprintf(tempstr, templen, ",randomattr1=%d(%s)", m_wRandomAttrID[1], attrdata->m_szDesc);
        else
            snprintf(tempstr, templen, ",randomattr1=%d(%s)", m_wRandomAttrID[1]);
        strncat(buff, tempstr, bufflen);
    }

    if (m_wRandomAttrID[2])
    {
        const ATTRIBUTE_DATA* attrdata = CDataManager<ATTRIBUTE_DATA>::GetInstance().GetData(m_wRandomAttrID[2]);
        if (attrdata)
            snprintf(tempstr, templen, ",randomattr2=%d(%s)", m_wRandomAttrID[2], attrdata->m_szDesc);
        else
            snprintf(tempstr, templen, ",randomattr2=%d(%s)", m_wRandomAttrID[2]);
        strncat(buff, tempstr, bufflen);
    }

    if (m_wRandomAttrID[3])
    {
        const ATTRIBUTE_DATA* attrdata = CDataManager<ATTRIBUTE_DATA>::GetInstance().GetData(m_wRandomAttrID[3]);
        if (attrdata)
            snprintf(tempstr, templen, ",randomattr3=%d(%s)", m_wRandomAttrID[3], attrdata->m_szDesc);
        else
            snprintf(tempstr, templen, ",randomattr3=%d(unknown)", m_wRandomAttrID[3]);
        strncat(buff, tempstr, bufflen);
    }

    if (m_wFifthRandomAttrID) {
        snprintf(tempstr, templen, ",randomattr4=%u", static_cast<unsigned>(m_wFifthRandomAttrID));
        strncat(buff, tempstr, bufflen);
    }

    if (m_wRune[0])
    {
        const RUNE_DATA* runedata = CDataManager<RUNE_DATA>::GetInstance().GetData(m_wRune[0]);
        if (runedata)
            snprintf(tempstr, templen, ",rune0=%d(%s)", m_wRune[0], runedata->szRuneName);
        else
            snprintf(tempstr, templen, ",rune0=%d(unknown)", m_wRune[0]);
        strncat(buff, tempstr, bufflen);
    }

    if (m_wRune[1])
    {
        const RUNE_DATA* runedata = CDataManager<RUNE_DATA>::GetInstance().GetData(m_wRune[1]);
        if (runedata)
            snprintf(tempstr, templen, ",rune1=%d(%s)", m_wRune[1], runedata->szRuneName);
        else
            snprintf(tempstr, templen, ",rune1=%d(unknown)", m_wRune[1]);
        strncat(buff, tempstr, bufflen);
    }

    if (m_wRune[2])
    {
        const RUNE_DATA* runedata = CDataManager<RUNE_DATA>::GetInstance().GetData(m_wRune[2]);
        if (runedata)
            snprintf(tempstr, templen, ",rune2=%d(%s)", m_wRune[2], runedata->szRuneName);
        else
            snprintf(tempstr, templen, ",rune2=%d(unknown)", m_wRune[2]);
        strncat(buff, tempstr, bufflen);
    }

    if (m_wRune[3])
    {
        const RUNE_DATA* runedata = CDataManager<RUNE_DATA>::GetInstance().GetData(m_wRune[3]);
        if (runedata)
            snprintf(tempstr, templen, ",rune3=%d(%s)", m_wRune[3], runedata->szRuneName);
        else
            snprintf(tempstr, templen, ",rune3=%d(unknown)", m_wRune[3]);
        strncat(buff, tempstr, bufflen);
    }

    if (m_wRune[4])
    {
        const RUNE_DATA* runedata = CDataManager<RUNE_DATA>::GetInstance().GetData(m_wRune[4]);
        if (runedata)
            snprintf(tempstr, templen, ",rune4=%d(%s)", m_wRune[4], runedata->szRuneName);
        else
            snprintf(tempstr, templen, ",rune4=%d(unknown)", m_wRune[4]);
        strncat(buff, tempstr, bufflen);
    }

    if (m_wRune[5])
    {
        const RUNE_DATA* runedata = CDataManager<RUNE_DATA>::GetInstance().GetData(m_wRune[5]);
        if (runedata)
            snprintf(tempstr, templen, ",rune5=%d(%s)", m_wRune[5], runedata->szRuneName);
        else
            snprintf(tempstr, templen, ",rune5=%d(unknown)", m_wRune[5]);
        strncat(buff, tempstr, bufflen);
    }

    if (m_byLuck)
    {
        snprintf(tempstr, templen, ",luck=%d", m_byLuck);
        strncat(buff, tempstr, bufflen);
    }

    if (m_byLevelupTimes)
    {
        snprintf(tempstr, templen, ",leveluptimes=%d", m_byLevelupTimes);
        strncat(buff, tempstr, bufflen);

        snprintf(tempstr, templen, ",levelupvalue=%d/%d/%d/%d/%d",
            m_byLevelupPhyPoint, m_byLevelupMagPoint, m_byLevelupTaoPoint, m_byLevelupTypeHidden, m_byLevelupPointHidden);
        strncat(buff, tempstr, bufflen);
    }

    if (m_dwSocketCombination)
    {
        snprintf(tempstr, templen, ",sockets=%d(%s/%s/%s)", m_dwSocketCombination,
            GetSocketTypeName(GetSocketType(0)), GetSocketTypeName(GetSocketType(1)), GetSocketTypeName(GetSocketType(2)));
        strncat(buff, tempstr, bufflen);
    }

    if (m_nSoulID[0])
    {
        const SOUL_DATA* souldata = CDataManager<SOUL_DATA>::GetInstance().GetData(m_nSoulID[0]);
        const ATTRIBUTE_DATA* attrdata = NULL;

        if (souldata)
            attrdata = CDataManager<ATTRIBUTE_DATA>::GetInstance().GetData(souldata->m_nAttrID);

        if (attrdata)
            snprintf(tempstr, templen, ",soul0=%d(%s)", m_nSoulID[0], attrdata->m_szDesc);
        else
            snprintf(tempstr, templen, ",soul0=%d(unknown)", m_nSoulID[0]);
        strncat(buff, tempstr, bufflen);
    }

    if (m_nSoulID[1])
    {
        const SOUL_DATA* souldata = CDataManager<SOUL_DATA>::GetInstance().GetData(m_nSoulID[1]);
        const ATTRIBUTE_DATA* attrdata = NULL;

        if (souldata)
            attrdata = CDataManager<ATTRIBUTE_DATA>::GetInstance().GetData(souldata->m_nAttrID);

        if (attrdata)
            snprintf(tempstr, templen, ",soul1=%d(%s)", m_nSoulID[1], attrdata->m_szDesc);
        else
            snprintf(tempstr, templen, ",soul1=%d(unknown)", m_nSoulID[1]);
        strncat(buff, tempstr, bufflen);
    }

    if (m_nSoulID[2])
    {
        const SOUL_DATA* souldata = CDataManager<SOUL_DATA>::GetInstance().GetData(m_nSoulID[2]);
        const ATTRIBUTE_DATA* attrdata = NULL;

        if (souldata)
            attrdata = CDataManager<ATTRIBUTE_DATA>::GetInstance().GetData(souldata->m_nAttrID);

        if (attrdata)
            snprintf(tempstr, templen, ",soul2=%d(%s)", m_nSoulID[2], attrdata->m_szDesc);
        else
            snprintf(tempstr, templen, ",soul2=%d(unknown)", m_nSoulID[2]);
        strncat(buff, tempstr, bufflen);
    }

    if (m_dwRoleID)
    {
        snprintf(tempstr, templen, ",roleid=%u", m_dwRoleID);
        strncat(buff, tempstr, bufflen);
    }

    if (m_dwCostMoney)
    {
        snprintf(tempstr, templen, ",costmoney=%d", m_dwCostMoney);
        strncat(buff, tempstr, bufflen);
    }
}

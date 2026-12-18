#ifndef _ITEM_H_
#define _ITEM_H_

#include "item_data.h"
#include "attribute_def.h"
#include <cstddef>

static const UINT8 ITEM_VERSION = 4;

class CCharacter;

struct ItemInfo
{
    UINT64 m_llGuid;
    INT32 m_nTemplateID;
    UINT8 m_byConSlot;
    UINT8 m_byItemSlot;
    // Occupies the original14..15 padding; every existing member offset stays fixed.
    UINT16 m_wFifthRandomAttrID;
    INT32 m_nCurDur;
    INT32 m_nMaxDur;
    UINT8 m_byBindType;
    UINT8 m_Exclusive;    // The client has this field, but its purpose is unknown and it is not used

    //The following attributes apply only to equipment
    //Whether identified
    UINT8 m_byIdentified;
    //Random attributes
    UINT16 m_wRandomAttrID[MAX_RANDOM_ATTR_COUNT];
    //Signature
    UINT32 m_dwRoleID;
    //Gold spent
    UINT32 m_dwCostMoney;

    //The following attributes apply only to weapons
    INT8 m_byLuck;  //Luck value

    //Weapon upgrade
    UINT8 m_byLevelupTimes;        // Weapon upgrade count
    UINT8 m_byLevelupPhyPoint;     // Attack points
    UINT8 m_byLevelupMagPoint;     // Magic points
    UINT8 m_byLevelupTaoPoint;     // Tao points
    UINT8 m_byLevelupTypeHidden;   // Hidden point type
    UINT8 m_byLevelupPointHidden;  // Hidden point value

    //Inscription
    UINT16 m_wRune[MAX_RUNE_COUNT];

    //The following attributes apply only to armor
    //Soul fusion
    UINT32 m_dwSocketCombination;       // Socket colors
    INT32 m_nSoulID[MAX_SOCKET_COUNT];  // Soul stones inserted into sockets

    ItemInfo()
    {
        memset(this, 0, sizeof(ItemInfo));
    }

    UINT16 GetRandomAttribute(unsigned index) const {
        return index < MAX_RANDOM_ATTR_COUNT ? m_wRandomAttrID[index] : index == 4 ? m_wFifthRandomAttrID : 0;
    }
    void SetRandomAttribute(unsigned index, UINT16 value) {
        if(index < MAX_RANDOM_ATTR_COUNT) m_wRandomAttrID[index] = value;
        else if(index == 4) m_wFifthRandomAttrID = value;
    }

    UINT8 GetSocketType(UINT8 socketindex) const
    {
        switch (socketindex)
        {
        case 0: return (m_dwSocketCombination & 0x000000FF);
        case 1: return (m_dwSocketCombination & 0x0000FF00) >> 8;
        case 2: return (m_dwSocketCombination & 0x00FF0000) >> 16;
        default: return SOCKET_NONE;
        }
    }

    template<typename T>
    void ReadBuf(T& t, UINT32& s, const char* pData)
    {
        memcpy(&t, pData+s, sizeof(T));
        s += sizeof(T);
    }

    template<typename T>
    void WriteBuf(T t, UINT32& s, char* pData) const
    {
        memcpy(pData+s, &t, sizeof(T));
        s += sizeof(T);
    }

    static const UINT32 HAS_IDENTIFIED      = 0x1;
    static const UINT32 HAS_RANDOM_ATTR_0   = 0x2;
    static const UINT32 HAS_RANDOM_ATTR_1   = 0x4;
    static const UINT32 HAS_RANDOM_ATTR_2   = 0x8;
    static const UINT32 HAS_RANDOM_ATTR_3   = 0x10;
    static const UINT32 HAS_RUNE0           = 0x20;
    static const UINT32 HAS_RUNE1           = 0x40;
    static const UINT32 HAS_RUNE2           = 0x80;
    static const UINT32 HAS_RUNE3           = 0x100;
    static const UINT32 HAS_RUNE4           = 0x200;
    static const UINT32 HAS_RUNE5           = 0x400;
    static const UINT32 HAS_LUCK            = 0x800;
    static const UINT32 HAS_LEVELUP         = 0x1000;
    static const UINT32 HAS_SOCKETS         = 0x2000;
    static const UINT32 HAS_SOUL0           = 0x4000;
    static const UINT32 HAS_SOUL1           = 0x8000;
    static const UINT32 HAS_SOUL2           = 0x10000;
    static const UINT32 HAS_ROLEID          = 0x20000;
    static const UINT32 HAS_COST_MONEY      = 0x40000;

    UINT32 Load(const char* pData)
    {
        UINT8 itemver = 0;
        UINT32 bufsize = 0;
        ReadBuf(itemver, bufsize, pData);

        memset(this, 0, sizeof(ItemInfo));

        switch (itemver)
        {
        case 1:
            return bufsize + Load_v1(pData + bufsize);
        case 2:
            return bufsize + Load_v2(pData + bufsize);
        case 3:
            return bufsize + Load_v3(pData + bufsize);
        case 4: {
            const UINT32 bytes = Load_v3(pData + bufsize);
            bufsize += bytes;
            ReadBuf(m_wFifthRandomAttrID, bufsize, pData);
            return bufsize;
        }
        default:
            WRN("Wrong Item Version: %d, Correct Item Version: %d", itemver, ITEM_VERSION);
            return 0;
        }
    }

    UINT32 Load_v1(const char* pData)
    {
        UINT32 bufsize = 0;
        UINT32 field_bits = 0;
        
        ReadBuf(m_llGuid, bufsize, pData);
        ReadBuf(m_nTemplateID, bufsize, pData);
        ReadBuf(m_byConSlot, bufsize, pData);
        ReadBuf(m_byItemSlot, bufsize, pData);
        ReadBuf((INT16&)m_nCurDur, bufsize, pData);
        ReadBuf((INT16&)m_nMaxDur, bufsize, pData);
        ReadBuf(m_byBindType, bufsize, pData);

        ReadBuf(field_bits, bufsize, pData);

        if (field_bits & HAS_IDENTIFIED)
        {
            ReadBuf(m_byIdentified, bufsize, pData);
        }

        if (field_bits & HAS_RANDOM_ATTR_0)
        {
            ReadBuf(m_wRandomAttrID[0], bufsize, pData);
        }

        if (field_bits & HAS_RANDOM_ATTR_1)
        {
            ReadBuf(m_wRandomAttrID[1], bufsize, pData);
        }

        if (field_bits & HAS_RANDOM_ATTR_2)
        {
            ReadBuf(m_wRandomAttrID[2], bufsize, pData);
        }

        if (field_bits & HAS_RANDOM_ATTR_3)
        {
            ReadBuf(m_wRandomAttrID[3], bufsize, pData);
        }

        if (field_bits & HAS_RUNE0)
        {
            ReadBuf(m_wRune[0], bufsize, pData);
        }

        if (field_bits & HAS_RUNE1)
        {
            ReadBuf(m_wRune[1], bufsize, pData);
        }

        if (field_bits & HAS_RUNE2)
        {
            ReadBuf(m_wRune[2], bufsize, pData);
        }

        if (field_bits & HAS_RUNE3)
        {
            ReadBuf(m_wRune[3], bufsize, pData);
        }

        if (field_bits & HAS_RUNE4)
        {
            ReadBuf(m_wRune[4], bufsize, pData);
        }

        if (field_bits & HAS_RUNE5)
        {
            ReadBuf(m_wRune[5], bufsize, pData);
        }

        if (field_bits & HAS_LUCK)
        {
            ReadBuf(m_byLuck, bufsize, pData);
        }

        if (field_bits & HAS_LEVELUP)
        {
            UINT8 use_less;
            ReadBuf(use_less, bufsize, pData);
            ReadBuf(use_less, bufsize, pData);
        }

        if (field_bits & HAS_SOCKETS)
        {
            ReadBuf(m_dwSocketCombination, bufsize, pData);
        }

        if (field_bits & HAS_SOUL0)
        {
            ReadBuf(m_nSoulID[0], bufsize, pData);
        }

        if (field_bits & HAS_SOUL1)
        {
            ReadBuf(m_nSoulID[1], bufsize, pData);
        }

        if (field_bits & HAS_SOUL2)
        {
            ReadBuf(m_nSoulID[2], bufsize, pData);
        }

        if (field_bits & HAS_ROLEID)
        {
            ReadBuf(m_dwRoleID, bufsize, pData);
        }

        if (field_bits & HAS_COST_MONEY)
        {
            ReadBuf(m_dwCostMoney, bufsize, pData);
        }

        return bufsize;
    }

    UINT32 Load_v2(const char* pData)
    {
        UINT32 bufsize = 0;
        UINT32 field_bits = 0;

        ReadBuf(m_llGuid, bufsize, pData);
        ReadBuf(m_nTemplateID, bufsize, pData);
        ReadBuf(m_byConSlot, bufsize, pData);
        ReadBuf(m_byItemSlot, bufsize, pData);
        ReadBuf((INT16&)m_nCurDur, bufsize, pData);
        ReadBuf((INT16&)m_nMaxDur, bufsize, pData);
        ReadBuf(m_byBindType, bufsize, pData);

        ReadBuf(field_bits, bufsize, pData);

        if (field_bits & HAS_IDENTIFIED)
        {
            ReadBuf(m_byIdentified, bufsize, pData);
        }

        if (field_bits & HAS_RANDOM_ATTR_0)
        {
            ReadBuf(m_wRandomAttrID[0], bufsize, pData);
        }

        if (field_bits & HAS_RANDOM_ATTR_1)
        {
            ReadBuf(m_wRandomAttrID[1], bufsize, pData);
        }

        if (field_bits & HAS_RANDOM_ATTR_2)
        {
            ReadBuf(m_wRandomAttrID[2], bufsize, pData);
        }

        if (field_bits & HAS_RANDOM_ATTR_3)
        {
            ReadBuf(m_wRandomAttrID[3], bufsize, pData);
        }

        if (field_bits & HAS_RUNE0)
        {
            ReadBuf(m_wRune[0], bufsize, pData);
        }

        if (field_bits & HAS_RUNE1)
        {
            ReadBuf(m_wRune[1], bufsize, pData);
        }

        if (field_bits & HAS_RUNE2)
        {
            ReadBuf(m_wRune[2], bufsize, pData);
        }

        if (field_bits & HAS_RUNE3)
        {
            ReadBuf(m_wRune[3], bufsize, pData);
        }

        if (field_bits & HAS_RUNE4)
        {
            ReadBuf(m_wRune[4], bufsize, pData);
        }

        if (field_bits & HAS_RUNE5)
        {
            ReadBuf(m_wRune[5], bufsize, pData);
        }

        if (field_bits & HAS_LUCK)
        {
            ReadBuf(m_byLuck, bufsize, pData);
        }

        if (field_bits & HAS_LEVELUP)
        {
            ReadBuf(m_byLevelupTimes, bufsize, pData);
            ReadBuf(m_byLevelupPhyPoint, bufsize, pData);
            ReadBuf(m_byLevelupMagPoint, bufsize, pData);
            ReadBuf(m_byLevelupTaoPoint, bufsize, pData);
            ReadBuf(m_byLevelupTypeHidden, bufsize, pData);
            ReadBuf(m_byLevelupPointHidden, bufsize, pData);
        }

        if (field_bits & HAS_SOCKETS)
        {
            ReadBuf(m_dwSocketCombination, bufsize, pData);
        }

        if (field_bits & HAS_SOUL0)
        {
            ReadBuf(m_nSoulID[0], bufsize, pData);
        }

        if (field_bits & HAS_SOUL1)
        {
            ReadBuf(m_nSoulID[1], bufsize, pData);
        }

        if (field_bits & HAS_SOUL2)
        {
            ReadBuf(m_nSoulID[2], bufsize, pData);
        }

        if (field_bits & HAS_ROLEID)
        {
            ReadBuf(m_dwRoleID, bufsize, pData);
        }

        if (field_bits & HAS_COST_MONEY)
        {
            ReadBuf(m_dwCostMoney, bufsize, pData);
        }

        return bufsize;
    }

    UINT32 Load_v3(const char* pData)
    {
        UINT32 bufsize = 0;
        UINT32 field_bits = 0;

        ReadBuf(m_llGuid, bufsize, pData);
        ReadBuf(m_nTemplateID, bufsize, pData);
        ReadBuf(m_byConSlot, bufsize, pData);
        ReadBuf(m_byItemSlot, bufsize, pData);
        ReadBuf(m_nCurDur, bufsize, pData);
        ReadBuf(m_nMaxDur, bufsize, pData);
        ReadBuf(m_byBindType, bufsize, pData);

        ReadBuf(field_bits, bufsize, pData);

        if (field_bits & HAS_IDENTIFIED)
        {
            ReadBuf(m_byIdentified, bufsize, pData);
        }

        if (field_bits & HAS_RANDOM_ATTR_0)
        {
            ReadBuf(m_wRandomAttrID[0], bufsize, pData);
        }

        if (field_bits & HAS_RANDOM_ATTR_1)
        {
            ReadBuf(m_wRandomAttrID[1], bufsize, pData);
        }

        if (field_bits & HAS_RANDOM_ATTR_2)
        {
            ReadBuf(m_wRandomAttrID[2], bufsize, pData);
        }

        if (field_bits & HAS_RANDOM_ATTR_3)
        {
            ReadBuf(m_wRandomAttrID[3], bufsize, pData);
        }

        if (field_bits & HAS_RUNE0)
        {
            ReadBuf(m_wRune[0], bufsize, pData);
        }

        if (field_bits & HAS_RUNE1)
        {
            ReadBuf(m_wRune[1], bufsize, pData);
        }

        if (field_bits & HAS_RUNE2)
        {
            ReadBuf(m_wRune[2], bufsize, pData);
        }

        if (field_bits & HAS_RUNE3)
        {
            ReadBuf(m_wRune[3], bufsize, pData);
        }

        if (field_bits & HAS_RUNE4)
        {
            ReadBuf(m_wRune[4], bufsize, pData);
        }

        if (field_bits & HAS_RUNE5)
        {
            ReadBuf(m_wRune[5], bufsize, pData);
        }

        if (field_bits & HAS_LUCK)
        {
            ReadBuf(m_byLuck, bufsize, pData);
        }

        if (field_bits & HAS_LEVELUP)
        {
            ReadBuf(m_byLevelupTimes, bufsize, pData);
            ReadBuf(m_byLevelupPhyPoint, bufsize, pData);
            ReadBuf(m_byLevelupMagPoint, bufsize, pData);
            ReadBuf(m_byLevelupTaoPoint, bufsize, pData);
            ReadBuf(m_byLevelupTypeHidden, bufsize, pData);
            ReadBuf(m_byLevelupPointHidden, bufsize, pData);
        }

        if (field_bits & HAS_SOCKETS)
        {
            ReadBuf(m_dwSocketCombination, bufsize, pData);
        }

        if (field_bits & HAS_SOUL0)
        {
            ReadBuf(m_nSoulID[0], bufsize, pData);
        }

        if (field_bits & HAS_SOUL1)
        {
            ReadBuf(m_nSoulID[1], bufsize, pData);
        }

        if (field_bits & HAS_SOUL2)
        {
            ReadBuf(m_nSoulID[2], bufsize, pData);
        }

        if (field_bits & HAS_ROLEID)
        {
            ReadBuf(m_dwRoleID, bufsize, pData);
        }

        if (field_bits & HAS_COST_MONEY)
        {
            ReadBuf(m_dwCostMoney, bufsize, pData);
        }

        return bufsize;
    }

    UINT32 Save(char* pData) const
    {
        UINT32 bufsize = 0;
        UINT32* field_bits = NULL;

        // Existing records remain byte-identical v3. v4 appends one WORD after
        // the full v3 body, and never steals a legacy rune/flag/cost field.
        WriteBuf(static_cast<UINT8>(m_wFifthRandomAttrID ? 4 : 3), bufsize, pData);
        WriteBuf(m_llGuid, bufsize, pData);
        WriteBuf(m_nTemplateID, bufsize, pData);
        WriteBuf(m_byConSlot, bufsize, pData);
        WriteBuf(m_byItemSlot, bufsize, pData);
        WriteBuf(m_nCurDur, bufsize, pData);
        WriteBuf(m_nMaxDur, bufsize, pData);
        WriteBuf(m_byBindType, bufsize, pData);

        field_bits = (UINT32*)(pData+bufsize);
        bufsize += sizeof(UINT32);

        *field_bits = 0;

        if (m_byIdentified)
        {
            *field_bits |= HAS_IDENTIFIED;
            WriteBuf(m_byIdentified, bufsize, pData);
        }

        if (m_wRandomAttrID[0])
        {
            *field_bits |= HAS_RANDOM_ATTR_0;
            WriteBuf(m_wRandomAttrID[0], bufsize, pData);
        }

        if (m_wRandomAttrID[1])
        {
            *field_bits |= HAS_RANDOM_ATTR_1;
            WriteBuf(m_wRandomAttrID[1], bufsize, pData);
        }

        if (m_wRandomAttrID[2])
        {
            *field_bits |= HAS_RANDOM_ATTR_2;
            WriteBuf(m_wRandomAttrID[2], bufsize, pData);
        }

        if (m_wRandomAttrID[3])
        {
            *field_bits |= HAS_RANDOM_ATTR_3;
            WriteBuf(m_wRandomAttrID[3], bufsize, pData);
        }

        if (m_wRune[0])
        {
            *field_bits |= HAS_RUNE0;
            WriteBuf(m_wRune[0], bufsize, pData);
        }

        if (m_wRune[1])
        {
            *field_bits |= HAS_RUNE1;
            WriteBuf(m_wRune[1], bufsize, pData);
        }

        if (m_wRune[2])
        {
            *field_bits |= HAS_RUNE2;
            WriteBuf(m_wRune[2], bufsize, pData);
        }

        if (m_wRune[3])
        {
            *field_bits |= HAS_RUNE3;
            WriteBuf(m_wRune[3], bufsize, pData);
        }

        if (m_wRune[4])
        {
            *field_bits |= HAS_RUNE4;
            WriteBuf(m_wRune[4], bufsize, pData);
        }

        if (m_wRune[5])
        {
            *field_bits |= HAS_RUNE5;
            WriteBuf(m_wRune[5], bufsize, pData);
        }

        if (m_byLuck)
        {
            *field_bits |= HAS_LUCK;
            WriteBuf(m_byLuck, bufsize, pData);
        }

        if (m_byLevelupTimes)
        {
            *field_bits |= HAS_LEVELUP;
            WriteBuf(m_byLevelupTimes, bufsize, pData);
            WriteBuf(m_byLevelupPhyPoint, bufsize, pData);
            WriteBuf(m_byLevelupMagPoint, bufsize, pData);
            WriteBuf(m_byLevelupTaoPoint, bufsize, pData);
            WriteBuf(m_byLevelupTypeHidden, bufsize, pData);
            WriteBuf(m_byLevelupPointHidden, bufsize, pData);
        }

        if (m_dwSocketCombination)
        {
            *field_bits |= HAS_SOCKETS;
            WriteBuf(m_dwSocketCombination, bufsize, pData);
        }

        if (m_nSoulID[0])
        {
            *field_bits |= HAS_SOUL0;
            WriteBuf(m_nSoulID[0], bufsize, pData);
        }

        if (m_nSoulID[1])
        {
            *field_bits |= HAS_SOUL1;
            WriteBuf(m_nSoulID[1], bufsize, pData);
        }

        if (m_nSoulID[2])
        {
            *field_bits |= HAS_SOUL2;
            WriteBuf(m_nSoulID[2], bufsize, pData);
        }

        if (m_dwRoleID)
        {
            *field_bits |= HAS_ROLEID;
            WriteBuf(m_dwRoleID, bufsize, pData);
        }

        if (m_dwCostMoney)
        {
            *field_bits |= HAS_COST_MONEY;
            WriteBuf(m_dwCostMoney, bufsize, pData);
        }

        if(m_wFifthRandomAttrID) WriteBuf(m_wFifthRandomAttrID, bufsize, pData);
        return bufsize;
    }

    void SaveString(char* buff, UINT32 bufflen) const;
};

static_assert(sizeof(ItemInfo) == 80, "ItemInfo layout must stay ABI-compatible");
static_assert(offsetof(ItemInfo,m_wFifthRandomAttrID)==14 && offsetof(ItemInfo,m_nCurDur)==16 &&
    offsetof(ItemInfo,m_wRandomAttrID)==28 && offsetof(ItemInfo,m_dwRoleID)==36 &&
    offsetof(ItemInfo,m_byLuck)==44 && offsetof(ItemInfo,m_wRune)==52 &&
    offsetof(ItemInfo,m_dwSocketCombination)==64 && offsetof(ItemInfo,m_nSoulID)==68,
    "Fifth attribute must consume only former padding");

struct Item
{
    Item();
    ~Item();

    void SetPos(UINT8 conslot, UINT8 itemslot);

    //When replacing equipment, unequip before equipping the replacement!
    void OnEquip(CCharacter* c, UINT16 refine, UINT8 cls, UINT8 slot);
    void OnUnEquip(CCharacter* c, UINT16 refine, UINT8 cls, UINT8 slot);

    INT32 GetWeight() const
    {
        if (m_pTemplate->m_byDurType == DURTYPE_STACK)
            return m_pTemplate->m_nWeight * m_iteminfo.m_nCurDur;
        else
            return m_pTemplate->m_nWeight;
    }

    const ITEM_DATA* m_pTemplate;
    ItemInfo m_iteminfo;
    BOOL m_bAttrEffective;

    //Debug function
    BOOL SetAttribute(INT32 index, UINT16 attrid);
    BOOL SetSocketColor(INT32 index, UINT8 color);
    BOOL SetSoul(INT32 index, INT32 soulid);
};

#endif // _ITEM_H_

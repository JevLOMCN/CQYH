#ifndef _DROP_H_
#define _DROP_H_

#include "scene_object.h"
#include <list>

struct Item;
class CRole;

struct DropContent
{
    struct DropMoney
    {
        INT32 moneytype;
        INT32 count;
    };

    enum
    {
        DROP_INVALID,
        DROP_ITEM,
        DROP_MONEY
    };

    UINT8 m_type;
    union
    {
        Item* m_item;
        DropMoney m_money;
    };
};

class CDrop : public CSceneObject
{
public:
    CDrop();
    virtual ~CDrop();

    enum DropState
    {
        DS_INVALID,
        DS_PROTECT, // Protected period: eligible characters may loot
        DS_PUBLIC,  // Protection expired: anyone may loot
        DS_PLAYER   // Player-discarded item: anyone may loot
    };

    BOOL Init(UINT32 dwObjID, const DropContent& content, DropState drop_state);
    BOOL UnInit(void);
    BOOL MainLoop();
    virtual INT32 GetObjType();
    void AddOwner(UINT32 dwRoleID);
    BOOL IsOwner(UINT32 dwRoleID) const;
    // Selection only; OnPickUp remains the authoritative mutation/ownership gate.
    bool CanAutoPick(UINT32 roleID, bool ownOnly) const {
        if (m_state == DS_INVALID || (m_state == DS_PROTECT && !IsOwner(roleID))) return false;
        if (ownOnly && !m_owners.empty() && !IsOwner(roleID)) return false;
        if (ownOnly && m_state == DS_PLAYER && !IsOwner(roleID)) return false;
        return true;
    }
	UINT32 PopOwner();

    INT32 OnPickUp(CRole* pRole);
    void DestroyContent();

    DropContent m_content;

private:
    DropState m_state;
    INT64 m_state_frame;    //Frame when the current state began
    void _SetState(DropState estate, INT64 frame = 0);

    std::set<UINT32> m_owners;
	typedef std::set<UINT32>::iterator iterowner;
};


#endif // _DROP_H_

#define ENABLE_DECLARECLASS_MACRO 1
#include "UnObjBas.h"
#undef ENABLE_DECLARECLASS_MACRO
// UE3 local compatibility build. Generated from the matching cooked package.
struct FEquipMeshExchangeInfo { FStringNoInit ExchangeMaterialPath,ExchangeEquipAppPath; };
struct FComposeNewNewConfigData { TArrayNoInit<INT> _ConsumItemID; };
class UAbilityEquipMeshExchangeComponent : public UAbilityComponent
{
public:
    TArrayNoInit<FEquipMeshExchangeInfo> EquipMeshExchangeInfoArr;
    DECLARE_CLASS(UAbilityEquipMeshExchangeComponent,UAbilityComponent,0,MMOGame)
};
IMPLEMENT_CLASS(UAbilityEquipMeshExchangeComponent)
class UAbilityRoleMountComponent : public UAbilityComponent
{
public:
    INT MountId;
    DECLARE_CLASS(UAbilityRoleMountComponent,UAbilityComponent,0,MMOGame)
};
IMPLEMENT_CLASS(UAbilityRoleMountComponent)
class UItemSlotActionListener_ItemTradeLock : public UObject, public IIItemSlotActionListener
{
public:
    DECLARE_CLASS(UItemSlotActionListener_ItemTradeLock,UObject,0,MMOGame)
    virtual UObject* GetUObjectInterfaceIItemSlotActionListener(){return this;}
    virtual INT GetSlotType(){return INDEX_NONE;}
    virtual UBOOL OnLeftMousePress(class UGFxObject* mc,BYTE SlotType,BYTE ContainerID,INT SlotID,UBOOL bDefault){return FALSE;}
    virtual UBOOL OnLeftMouseClick(class UGFxObject* mc,BYTE SlotType,BYTE ContainerID,INT SlotID,UBOOL bDefault){return FALSE;}
    virtual UBOOL OnRightMouseClick(class UGFxObject* mc,BYTE SlotType,BYTE ContainerID,INT SlotID,UBOOL bDefault){return FALSE;}
    virtual UBOOL OnDragDrop(class UGFxObject* SrcSlotMC,class UGFxObject* DestSlotMC,BYTE SrcSlotType,BYTE SrcContainerID,INT SrcSlotID,BYTE DestSlotType,BYTE DestContainerID,INT DestSlotID){return FALSE;}
    virtual UBOOL OnDoubleClickSlot(class UGFxObject* SrcSlotMC,BYTE SrcSlotType,BYTE SrcContainerID,INT SrcSlotID,UBOOL bDefault){return FALSE;}
    virtual void eventOnUnSubscribeItemSlotAction(){ProcessEvent(FindFunctionChecked(MMOGAME_OnUnSubscribeItemSlotAction),NULL);}
    virtual void eventOnSubscribeItemSlotAction(){ProcessEvent(FindFunctionChecked(MMOGAME_OnSubscribeItemSlotAction),NULL);}
    NO_DEFAULT_CONSTRUCTOR(UItemSlotActionListener_ItemTradeLock)
};
IMPLEMENT_CLASS(UItemSlotActionListener_ItemTradeLock)
class UItemSlotActionListener_ItemTradeUnlock : public UObject, public IIItemSlotActionListener
{
public:
    DECLARE_CLASS(UItemSlotActionListener_ItemTradeUnlock,UObject,0,MMOGame)
    virtual UObject* GetUObjectInterfaceIItemSlotActionListener(){return this;}
    virtual INT GetSlotType(){return INDEX_NONE;}
    virtual UBOOL OnLeftMousePress(class UGFxObject* mc,BYTE SlotType,BYTE ContainerID,INT SlotID,UBOOL bDefault){return FALSE;}
    virtual UBOOL OnLeftMouseClick(class UGFxObject* mc,BYTE SlotType,BYTE ContainerID,INT SlotID,UBOOL bDefault){return FALSE;}
    virtual UBOOL OnRightMouseClick(class UGFxObject* mc,BYTE SlotType,BYTE ContainerID,INT SlotID,UBOOL bDefault){return FALSE;}
    virtual UBOOL OnDragDrop(class UGFxObject* SrcSlotMC,class UGFxObject* DestSlotMC,BYTE SrcSlotType,BYTE SrcContainerID,INT SrcSlotID,BYTE DestSlotType,BYTE DestContainerID,INT DestSlotID){return FALSE;}
    virtual UBOOL OnDoubleClickSlot(class UGFxObject* SrcSlotMC,BYTE SrcSlotType,BYTE SrcContainerID,INT SrcSlotID,UBOOL bDefault){return FALSE;}
    virtual void eventOnUnSubscribeItemSlotAction(){ProcessEvent(FindFunctionChecked(MMOGAME_OnUnSubscribeItemSlotAction),NULL);}
    virtual void eventOnSubscribeItemSlotAction(){ProcessEvent(FindFunctionChecked(MMOGAME_OnSubscribeItemSlotAction),NULL);}
    NO_DEFAULT_CONSTRUCTOR(UItemSlotActionListener_ItemTradeUnlock)
};
IMPLEMENT_CLASS(UItemSlotActionListener_ItemTradeUnlock)
class UMMORTRoom : public UObject
{
public:
    UObject* streamUIShow;
    UObject* GFXPlayer;
    UObject* PC;
    FStringNoInit streamPath;
    FName CameraTag;
    BITFIELD bInited:1;
    DECLARE_CLASS(UMMORTRoom,UObject,0,MMOGame)
};
IMPLEMENT_CLASS(UMMORTRoom)
class UMMOUIArmsSpiritExtractPanel : public UMMOUIBaseSlotContainer
{
public:
    INT _ContainerID;
    INT _SlotID;
    INT _ArmsSpiritID;
    DECLARE_CLASS(UMMOUIArmsSpiritExtractPanel,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIArmsSpiritExtractPanel)
class UMMOUIArmsSpiritInjectPanel : public UMMOUIBaseSlotContainer
{
public:
    INT _EquipContainerID;
    INT _EquipSlotID;
    INT _ArmsContainerID;
    INT _ArmsSlotID;
    BITFIELD _itemOK:1;
    DECLARE_CLASS(UMMOUIArmsSpiritInjectPanel,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIArmsSpiritInjectPanel)
class UMMOUIArmsSpiritRefinePanel : public UMMOUIBaseSlotContainer
{
public:
    FOperationItemBagPos _RefineAttrEquip;
    FOperationItemBagPos _RefineAttrEquipPending;
    BITFIELD _IsItemOK:1;
    BITFIELD _IsMoneyOK:1;
    BITFIELD _IsCsumOK:1;
    TArrayNoInit<INT> _CurCnsmItems;
    TArrayNoInit<INT> _ConfirmAttrFxIdx;
    UObject* _ConfirmBox;
    DECLARE_CLASS(UMMOUIArmsSpiritRefinePanel,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIArmsSpiritRefinePanel)
class UMMOUIArmsSpiritTenRefinePanel : public UMMOUIBaseSlotContainer
{
public:
    INT _SelectAttrLevel;
    FOperationItemBagPos _RefineAttrEquip;
    FOperationItemBagPos _RefineAttrEquipPending;
    BITFIELD _IsItemOK:1;
    BITFIELD _IsMoneyOK:1;
    BITFIELD _IsCsumOK:1;
    TArrayNoInit<INT> _CurCnsmItems;
    TArrayNoInit<INT> _ConfirmAttrFxIdx;
    UObject* _ConfirmBox;
    DECLARE_CLASS(UMMOUIArmsSpiritTenRefinePanel,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIArmsSpiritTenRefinePanel)
class UMMOUIBattleChickenResult : public UMMOUIBaseSlotContainer
{
public:
    DECLARE_CLASS(UMMOUIBattleChickenResult,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIBattleChickenResult)
class UMMOUIBattleRoyaleResult : public UMMOUIBaseSlotContainer
{
public:
    DECLARE_CLASS(UMMOUIBattleRoyaleResult,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIBattleRoyaleResult)
class UMMOUIBattleRoyaleState : public UMMOUIBaseSlotContainer
{
public:
    INT _ApRunTotalCnt;
    DECLARE_CLASS(UMMOUIBattleRoyaleState,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIBattleRoyaleState)
class UMMOUIBattleRoyaleWait : public UMMOUIBaseSlotContainer
{
public:
    DECLARE_CLASS(UMMOUIBattleRoyaleWait,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIBattleRoyaleWait)
class UMMOUIComposeNew : public UMMOUIBaseSlotContainer
{
public:
    TArrayNoInit<FStringNoInit> UI_TITLE_TEXT;
    UObject* _MajorSlotMc[2];
    UObject* _MinorSlotMc[4];
    UObject* _ConfirmCmpsBtn;
    INT _CurComposeType;
    INT COMPOSE_NEW_PUT_ITEM_CNT;
    FOperationItemBagPos _ToComposeCnsmPos[6];
    INT _MajorIdx;
    UObject* _ConfirmBox;
    DECLARE_CLASS(UMMOUIComposeNew,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIComposeNew)
class UMMOUIComposeNewNew : public UMMOUIBaseSlotContainer
{
public:
    FStringNoInit UI_TITLE_TEXT;
    FStringNoInit UI_TEXT_NOTICE;
    FStringNoInit UI_BTN_CONFIRM;
    INT _ComposeNewNewMnyCost;
    FComposeNewNewConfigData _LocalCfg;
    INT COMPOSE_NEW_PUT_ITEM_CNT;
    FOperationItemBagPos _ToComposeCnsmPos[6];
    FOperationItemBagPos _ResultItemPos;
    UObject* _MinorSlotMc[6];
    UObject* _ResultSlotMc;
    UObject* _ConfirmCmpsBtn;
    UObject* _ConfirmBox;
    DECLARE_CLASS(UMMOUIComposeNewNew,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIComposeNewNew)
class UMMOUIConsign : public UMMOUIBaseSlotContainer
{
public:
    FStringNoInit UI_TITLE_TEXT;
    FStringNoInit UI_TEXT_ITEMOWNER;
    FStringNoInit UI_TEXT_ITEMCNT;
    FStringNoInit UI_TEXT_ITEMPRICE;
    FStringNoInit UI_TEXT_BUYCNT;
    FStringNoInit UI_TEXT_BUYPRICE;
    FStringNoInit UI_BTN_BUY;
    FStringNoInit UI_BTN_RESET;
    TArrayNoInit<FStringNoInit> UI_DROPDOWNMENU_PRICE;
    TArrayNoInit<FStringNoInit> UI_DROPDOWNMENU_TYPE;
    FStringNoInit UI_TEXT_UNITPRICE;
    TArrayNoInit<BYTE> UI_MainFilterBtn;
    INT CurrentSellingItemContainerID;
    INT CurrentSellingItemSlotID;
    UObject* ConfirmMsgBox;
    FLOAT CurrentTime;
    BITFIELD Refresh:1;
    FLOAT freshTime;
    DECLARE_CLASS(UMMOUIConsign,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIConsign)
class UMMOUICQPower : public UMMOUIBaseSlotContainer
{
public:
    FStringNoInit UI_TEXT_TITLE;
    FStringNoInit UI_TEXT_LIST_TITLE;
    FStringNoInit UI_TEXT_BTN_UPGRADE;
    FStringNoInit UI_TEXT_BTN_NEXT_STAGE;
    INT _CurUpgradeItemId;
    INT _CurUpgradeItemCnt;
    BITFIELD _IsCsumOK:1;
    BITFIELD _IsDataReseted:1;
    INT _LastProgressLv;
    TArrayNoInit<BYTE> _AllShowAttrCfg;
    TArrayNoInit<BYTE> _CurShowAttr;
    UObject* _ParticleEffectMC;
    FStringNoInit _UpgradeFX;
    FStringNoInit _NextFX;
    TArrayNoInit<FStringNoInit> _StateFX;
    FStringNoInit _EffectCamTag;
    FStringNoInit _EffectPosTag;
    INT _CurShowStateFxIdx;
    DECLARE_CLASS(UMMOUICQPower,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUICQPower)
class UMMOUIDailyActivityEntrace : public UMMOUIBaseSlotContainer
{
public:
    BITFIELD MonthlyCardDailyRewardShow:1;
    DECLARE_CLASS(UMMOUIDailyActivityEntrace,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIDailyActivityEntrace)
class UMMOUIDailyReward : public UMMOUIBase
{
public:
    TArrayNoInit<FStringNoInit> UI_TITLE_TEXT;
    FStringNoInit UI_RADIOBTN_CURTERM;
    FStringNoInit UI_RADIOBTN_PRETERM;
    FStringNoInit UI_BTN_BUY;
    FStringNoInit UI_BTN_RECEIVE;
    FStringNoInit UI_TEXT_REMAINING;
    FStringNoInit UI_TEXT_REMAININGTIME;
    FStringNoInit UI_TEXT_NOTICE;
    FStringNoInit UI_TEXT_TYPESELECT_AWAKE;
    FStringNoInit UI_TEXT_TYPESELECT_NOTICE;
    FStringNoInit UI_TEXT_NOTICE_MAFAZHAN;
    INT _CurDailyRewardType;
    INT _CurMonthOffset;
    DECLARE_CLASS(UMMOUIDailyReward,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIDailyReward)
class UMMOUIDailySignInEx : public UMMOUIBase
{
public:
    DECLARE_CLASS(UMMOUIDailySignInEx,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIDailySignInEx)
class UMMOUIDaoYuSettingPanel : public UMMOUIBase
{
public:
    DECLARE_CLASS(UMMOUIDaoYuSettingPanel,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIDaoYuSettingPanel)
class UMMOUIDaoYuTipsPanel : public UMMOUIBase
{
public:
    DECLARE_CLASS(UMMOUIDaoYuTipsPanel,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIDaoYuTipsPanel)
class UMMOUIDecomposeSettings : public UMMOUIBase
{
public:
    FStringNoInit UI_TEXT_PANL_TITLE;
    FStringNoInit UI_TEXT_LEVEL_TITLE;
    FStringNoInit UI_TEXT_ATTR_TITLE;
    FStringNoInit UI_TEXT_BUTN;
    TArrayNoInit<BYTE> _DecmpsAttrCfg;
    INT _CurEquipDecomposeSettings;
    INT _MaxEquipLvSettingCnt;
    DECLARE_CLASS(UMMOUIDecomposeSettings,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIDecomposeSettings)
class UMMOUIDouyinPromotion : public UMMOUIBase
{
public:
    FStringNoInit UI_TEXT_DESC;
    DECLARE_CLASS(UMMOUIDouyinPromotion,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIDouyinPromotion)
class AMMOUIEffectActor : public AActor
{
public:
    FLOAT MaxScale;
    FLOAT DurationTime;
    FLOAT FadeInTime;
    FLOAT FadeOutTime;
    FLOAT HoldTime;
    BITFIELD IsUsingFlag:1;
    INT effectIndex;
    FStringNoInit GroupName;
    BYTE CurEffectState;
    UObject* SkeletalMeshComp;
    UObject* StaticMeshComp;
    UObject* ParticleSystemComp;
    UObject* ActorAT;
    TArrayNoInit<UObject*> AttachParticleSystem;
    UObject* RootMaterialController;
    FScriptDelegate __EffectFinishPlay__Delegate;
    DECLARE_CLASS(AMMOUIEffectActor,AActor,0,MMOGame)
};
IMPLEMENT_CLASS(AMMOUIEffectActor)
class UMMOUIEquipRefineAttr : public UMMOUIBaseSlotContainer
{
public:
    FStringNoInit UI_TEXT_REFN_TITLE;
    FStringNoInit UI_TEXT_NHRT_TITLE;
    FStringNoInit UI_TEXT_ATTR_REFN_TITLE;
    FStringNoInit UI_TEXT_ATTR_APPLY_TITLE;
    FStringNoInit UI_TEXT_ATTR_NHRT_TITLE;
    FStringNoInit UI_TEXT_BTN_REFN;
    FStringNoInit UI_TEXT_BTN_REFN_APPLY;
    FStringNoInit UI_TEXT_BTN_NHRT_ATTR;
    FStringNoInit UI_TEXT_ADD_ATTR;
    FStringNoInit UI_TEXT_BTN_HINT_TO_ADD;
    FStringNoInit UI_TEXT_ATTR_POWER_TITLE;
    FStringNoInit UI_TEXT_TITLE_HINT;
    FStringNoInit UI_ERROR_TEXT_LOCKCOUNTOVER2;
    UObject* _OpItemSlot;
    FOperationItemBagPos _RefineAttrEquip;
    FOperationItemBagPos _RefineAttrEquipPending;
    UObject* _NhrtFromSlot;
    FOperationItemBagPos _NhrtFromEquip;
    INT _CurPanelType;
    BITFIELD _IsItemOK:1;
    BITFIELD _IsMoneyOK:1;
    BITFIELD _IsCsumOK:1;
    BITFIELD _IsConfirmedDiscard:1;
    INT _MnyCostsForEquipRefineAttr;
    TArrayNoInit<INT> _CurCnsmItems;
    TArrayNoInit<INT> _CurCnsmItemNeeds;
    TArrayNoInit<INT> _AttrLockState;
    TArrayNoInit<INT> _LastPendingAttrId;
    TArrayNoInit<INT> _ConfirmAttrFxIdx;
    INT MAX_Cnsm;
    FOperationItemBagPos _CnsmItemPos[3];
    UObject* _CnsmItemSlot[3];
    UObject* _ConfirmBox;
    FLOAT _NhrtCnfmCD;
    INT _NhrtCnfmCDint;
    INT _IsIgnoreMultiClassToSingleNhrt;
    INT _NhrtCnsmItemId;
    INT _NhrtCnsmItemCnt;
    FStringNoInit _FxAttr;
    DECLARE_CLASS(UMMOUIEquipRefineAttr,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIEquipRefineAttr)
class UMMOUIEquipSkill : public UMMOUIBaseSlotContainer
{
public:
    FStringNoInit UI_TITLE_TEXT;
    FStringNoInit UI_BTN_SELECT;
    FStringNoInit UI_BTN_ACTIVATE;
    FStringNoInit UI_TEXT_NOTACTIVATE;
    TArrayNoInit<FStringNoInit> UI_TEXT_LOCKTITLE;
    INT _CurOperationSkillSlot;
    INT _CurConsumeItemTemplateID;
    FOperationItemBagPos _ToOpEquip;
    FStringNoInit _CurLimitedEquipType;
    BITFIELD _IsRuneItemCntOK:1;
    UObject* _EquipSlotMc;
    UObject* _ConsumeItemSlotMc;
    UObject* _ConfirmTryGetSkillBtn;
    UObject* _ConfirmBox;
    DECLARE_CLASS(UMMOUIEquipSkill,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIEquipSkill)
class UMMOUIEquipSocketAdd : public UMMOUIBaseSlotContainer
{
public:
    INT _EquipSocketAddCusmID;
    INT _EquipSocketAddMnyCost;
    INT _EquipSocketRfinCusmID;
    INT _EquipSocketRfinMnyCost;
    INT _CurConsumeItemID;
    BYTE _CurPanelType;
    UObject* _EquipSketAddToSlotMc;
    UObject* _ConsumeItemSlotMc;
    UObject* _ConfirmAddBtn;
    FOperationItemBagPos _ToAddSketEquip;
    UObject* _ConfirmBox;
    DECLARE_CLASS(UMMOUIEquipSocketAdd,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIEquipSocketAdd)
class UMMOUIEquipSocketInherit : public UMMOUIBaseSlotContainer
{
public:
    INT _EquipSocketInheritCusmCnt;
    TArrayNoInit<INT> _EquipSocketInheritMnyCost;
    INT _CurConsumeItemTemplateID;
    BITFIELD _IsSpecialMode:1;
    UObject* _EquipNhrtFromSlotMc;
    UObject* _EquipNhrtToSlotMc;
    UObject* _ConfirmInheritESocketBtn;
    FOperationItemBagPos _NhrtFromEquip;
    FOperationItemBagPos _NhrtToEquip;
    UObject* _ConfirmBox;
    DECLARE_CLASS(UMMOUIEquipSocketInherit,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIEquipSocketInherit)
class UMMOUIEquipSocketMake : public UMMOUIBaseSlotContainer
{
public:
    INT _EquipSocketAddCusmID;
    INT _EquipSocketAddMnyCost;
    INT _ToMakeSocketIdx;
    INT _ToMakeSocketType;
    INT _CurConsumeItemID;
    BYTE _CurPanelType;
    UObject* _EquipSketAddToSlotMc;
    UObject* _ConsumeItemSlotMc;
    UObject* _ConfirmAddBtn;
    FOperationItemBagPos _ToAddSketEquip;
    UObject* _ConfirmBox;
    DECLARE_CLASS(UMMOUIEquipSocketMake,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIEquipSocketMake)
class UMMOUIEquipSocketRfin : public UMMOUIBaseSlotContainer
{
public:
    INT _EquipSocketRfinCusmID;
    INT _EquipSocketRfinMnyCost;
    TArrayNoInit<BYTE> _RfinListSocketTypesCfg;
    INT _CurConsumeItemID;
    INT _ToRfinSocketIdx;
    INT _ToRfinSocketType;
    UObject* _EquipSketRfinToSlotMc;
    UObject* _ConsumeItemSlotMc;
    UObject* _ConfirmRfinBtn;
    FOperationItemBagPos _ToRfinSketEquip;
    UObject* _ConfirmBox;
    FStringNoInit _CurToRfinSocketName;
    DECLARE_CLASS(UMMOUIEquipSocketRfin,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIEquipSocketRfin)
class UMMOUIEquipSocketRplc : public UMMOUIBaseSlotContainer
{
public:
    INT _EquipSocketRplcCusmID;
    INT _EquipSocketRplcMnyCost;
    INT _CurConsumeItemID;
    UObject* _EquipSketRplcToSlotMc;
    UObject* _ConsumeItemSlotMc;
    UObject* _ConfirmRplcBtn;
    UObject* _ConfirmRefreshBtn;
    UObject* _ConfirmBox;
    FOperationItemBagPos _ToRplcSketEquip;
    TArrayNoInit<INT> _CurRplcSockets;
    DECLARE_CLASS(UMMOUIEquipSocketRplc,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIEquipSocketRplc)
class UMMOUIEquipTopGradeAttrRefine : public UMMOUIBaseSlotContainer
{
public:
    FStringNoInit UI_TEXT_REFN_TITLE;
    FStringNoInit UI_TEXT_ATTR_REFN_TITLE;
    FStringNoInit UI_TEXT_ATTR_APPLY_TITLE;
    FStringNoInit UI_TEXT_BTN_REFN;
    FStringNoInit UI_TEXT_BTN_REFN_APPLY;
    FStringNoInit UI_TEXT_ADD_ATTR;
    FStringNoInit UI_TEXT_TITLE_HINT;
    FStringNoInit UI_ERROR_TEXT_LOCKCOUNTOVER2;
    FStringNoInit UI_TEXT_CONFIRMREPLACEREFINEATTR;
    FStringNoInit UI_TEXT_CONFIRMGIVEUPREPLACEREFINEATTR;
    FStringNoInit UI_TEXT_CONFIRMGIVEUPREPLACEREFINESPECATTR;
    UObject* _OpItemSlot;
    FOperationItemBagPos _RefineAttrEquip;
    FOperationItemBagPos _RefineAttrEquipPending;
    BITFIELD _IsItemOK:1;
    BITFIELD _IsMoneyOK:1;
    BITFIELD _IsCsumOK:1;
    TArrayNoInit<INT> _CurCnsmItems;
    TArrayNoInit<INT> _CurCnsmItemNeeds;
    TArrayNoInit<INT> _AttrLockState;
    TArrayNoInit<INT> _LastPendingAttrId;
    TArrayNoInit<INT> _ConfirmAttrFxIdx;
    UObject* _ConfirmBox;
    FStringNoInit _FxAttr;
    DECLARE_CLASS(UMMOUIEquipTopGradeAttrRefine,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIEquipTopGradeAttrRefine)
class UMMOUIEquipUpgdReset : public UMMOUIBaseSlotContainer
{
public:
    FStringNoInit UI_TEXT_TITLE;
    FStringNoInit UI_TEXT_DESC;
    FStringNoInit UI_TEXT_BTN_CONFIRM;
    FStringNoInit UI_TEXT_BTN_CANCEL;
    FOperationItemBagPos _EquipUpgdReset;
    BITFIELD _IsItemOK:1;
    BITFIELD _IsMoneyOK:1;
    INT _MnyCostsForEquipUpgdReset;
    UObject* _OpItemSlot;
    DECLARE_CLASS(UMMOUIEquipUpgdReset,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIEquipUpgdReset)
class UMMOUIEquipUpgrade : public UMMOUIBaseSlotContainer
{
public:
    FStringNoInit UI_TEXT_WAPN_UPGD_TITLE;
    FStringNoInit UI_TEXT_BAR_TITLE;
    BITFIELD _IsCsumOK:1;
    BITFIELD _IsMoneyOK:1;
    INT _MnyCosts;
    TArrayNoInit<INT> _CurCnsmItems;
    FOperationItemBagPos _ItemSlotBagPos[3];
    UObject* _ItemSlot[3];
    INT _CurPanelType;
    DECLARE_CLASS(UMMOUIEquipUpgrade,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIEquipUpgrade)
class UMMOUIEquipUpgradeNhrt : public UMMOUIBaseSlotContainer
{
public:
    TArrayNoInit<FStringNoInit> UI_TITLE_TEXT;
    FStringNoInit UI_TEXT_NHRT_FROM;
    FStringNoInit UI_TEXT_NHRT_TO;
    FStringNoInit UI_TEXT_BTN_NHRT_ATTR;
    UObject* _OpItemSlot;
    FOperationItemBagPos _NhrtToEquip;
    UObject* _NhrtFromSlot;
    FOperationItemBagPos _NhrtFromEquip;
    INT _CurPanelType;
    BITFIELD _IsItemOK:1;
    BITFIELD _IsMoneyOK:1;
    BITFIELD _IsCsumOK:1;
    BITFIELD _IsConfirmedDiscard:1;
    INT _MnyCostsForNhrt;
    TArrayNoInit<INT> _CurCnsmItems;
    TArrayNoInit<INT> _ConfirmAttrFxIdx;
    INT MAX_Cnsm;
    FOperationItemBagPos _CnsmItemPos[3];
    UObject* _CnsmItemSlot[3];
    UObject* _ConfirmBox;
    FLOAT _NhrtCnfmCD;
    INT _NhrtCnfmCDint;
    INT _IsIgnoreMultiClassToSingleNhrt;
    FStringNoInit _FxAttr;
    INT _WapnSkillNhrtItemCnt;
    INT _WapnSkillNhrtMnyCost;
    INT _RefnAttrNhrtItemId;
    INT _RefnAttrNhrtItemCnt;
    TArrayNoInit<INT> _EquipSocketNhrtMnyCost;
    INT _WapnUpgdNhrtItemCnt;
    INT _EquipWapnUpgdNhrtMnyCost;
    INT _EquipUpgdNhrtItemCnt;
    INT _EquipEquipUpgdNhrtMnyCost;
    INT _SpecAttrNhrtMnyCost;
    INT _SpecAttrNhrtItemId;
    INT _SpecAttrNhrtItemCnt;
    TArrayNoInit<FStringNoInit> _SpecAttrNhrtPartLimit;
    DECLARE_CLASS(UMMOUIEquipUpgradeNhrt,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIEquipUpgradeNhrt)
class UMMOUIExpBooster : public UMMOUIBase
{
public:
    FStringNoInit UI_TITLE_TEXT;
    FStringNoInit UI_NOTICE_TEXT;
    FStringNoInit UI_MONSTER_TEXT;
    FStringNoInit UI_OUTPUT_TEXT;
    FStringNoInit UI_EXP_TEXT;
    FStringNoInit UI_MISSIONDIFF_TEXT;
    FStringNoInit UI_COSTTIME_TEXT;
    FStringNoInit UI_COST_TEXT;
    FStringNoInit UI_BTN_START;
    FStringNoInit UI_BTN_REFRESH;
    FStringNoInit UI_COUNTDOWN_TEXT;
    FStringNoInit UI_COUNTDOWN_HOUR_TEXT;
    FStringNoInit UI_COUNTDOWN_MIN_TEXT;
    FStringNoInit UI_COMPLETE_TEXT;
    FStringNoInit UI_TROPHY_TEXT;
    FStringNoInit UI_AWARDSELECT_TEXT;
    FStringNoInit UI_BTN_RECEIVE;
    FStringNoInit UI_BTN_CANCEL;
    BYTE _CurUIType;
    INT _ExpBoosterInfoID;
    INT _WillingApplyMnyType;
    INT _WillingApplyLevel;
    INT _CurConvertRate;
    UObject* _ConfirmBox;
    DECLARE_CLASS(UMMOUIExpBooster,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIExpBooster)
class UMMOUIExpBoosterClassic : public UMMOUIBase
{
public:
    UObject* _ConfirmBox;
    DECLARE_CLASS(UMMOUIExpBoosterClassic,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIExpBoosterClassic)
class UMMOUIFollowWeChatPanel : public UMMOUIBase
{
public:
    DECLARE_CLASS(UMMOUIFollowWeChatPanel,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIFollowWeChatPanel)
class UMMOUIFollowWeChatPanel2 : public UMMOUIBase
{
public:
    DECLARE_CLASS(UMMOUIFollowWeChatPanel2,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIFollowWeChatPanel2)
class UMMOUIGameSettingPanel : public UMMOUIBase
{
public:
    FStringNoInit UI_TEXT_AUTOGAMESTART;
    FStringNoInit UI_TEXT_AUTOGAMESUMMARYTIME;
    FStringNoInit UI_TEXT_AUTOGAMESUMMARYINCOME;
    FStringNoInit UI_TEXT_CONFIRMAUTODECOMPOSEWOMAEQUIP;
    FStringNoInit UI_TEXT_CONFIRMAUTOSPELLISNOTEQUIP;
    FStringNoInit UI_TEXT_SKILLNOTEQUIP;
    FStringNoInit UI_TEXT_PROTECT9_DESCPREFIX;
    FStringNoInit UI_TEXT_PROTECT9_DESCSUFFIX;
    FStringNoInit UI_TEXT_PROTECT10_DESCPREFIX;
    FStringNoInit UI_TEXT_PROTECT10_DESCSUFFIX;
    FStringNoInit UI_TEXT_AUTOREPAIREQUIP;
    TArrayNoInit<BYTE> AssistSettingList;
    UObject* GpDataManager;
    BYTE ClassType;
    INT startSec;
    INT totalGetExp;
    INT totalGetGold;
    INT totalGetSilver;
    BITFIELD autoGameFlag:1;
    INT assistIdx;
    TArrayNoInit<UObject*> cacheDetailInfoArray;
    DECLARE_CLASS(UMMOUIGameSettingPanel,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIGameSettingPanel)
class UMMOUIGemCompose : public UMMOUIBaseSlotContainer
{
public:
    INT _CurContainerID;
    INT _CurSlotID;
    DECLARE_CLASS(UMMOUIGemCompose,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIGemCompose)
class UMMOUIGiftPackage : public UMMOUIBase
{
public:
    FStringNoInit UI_TITLE_THEMEDAY;
    TArrayNoInit<FStringNoInit> UI_TEXT_THEMEDAY;
    TArrayNoInit<FStringNoInit> UI_TEXT_WEEKDAY;
    FStringNoInit UI_BUTTON_GOTOGUIDE;
    FStringNoInit UI_TITLE_SELECTAREA;
    FStringNoInit UI_TITLE_SELECTDESC;
    FStringNoInit UI_TEXT_THEMEITEM;
    FStringNoInit UI_TEXT_SELECTEDONE;
    FStringNoInit UI_TEXT_FIXEDITEM;
    FStringNoInit UI_TEXT_NOTNEEDSELECTED;
    FStringNoInit UI_TEXT_SELECTITEM;
    FStringNoInit UI_TEXT_SELECTTHREE;
    TArrayNoInit<FStringNoInit> UI_BUTTON_BUY;
    FStringNoInit UI_TEXT_MYYUANBAO;
    FStringNoInit UI_TEXT_RECHARGE;
    FStringNoInit UI_TEXT_GOTOTHEMEDAYSELECT;
    FStringNoInit UI_TEXT_SELECTDESC;
    FStringNoInit UI_TEXT_BUYTHEMEGIFTPACKAGECONFIRM;
    FStringNoInit UI_ERROR_THEMEITEMNOTSELECTED;
    FStringNoInit UI_ERROR_SELFSELECTITEMNOTSELECTED;
    FStringNoInit UI_ERROR_SELFSELECTITEMSELECTEDTHREE;
    FStringNoInit UI_ERROR_ITEMMUTUAL;
    FStringNoInit UI_ERROR_ISNOTCURRENTDAY;
    FStringNoInit TitlePicPath;
    DECLARE_CLASS(UMMOUIGiftPackage,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIGiftPackage)
class UMMOUIGMMConsign : public UMMOUIBaseSlotContainer
{
public:
    DECLARE_CLASS(UMMOUIGMMConsign,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIGMMConsign)
class UMMOUIGrowUpPanel : public UMMOUIBase
{
public:
    INT _MainIdx;
    DECLARE_CLASS(UMMOUIGrowUpPanel,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIGrowUpPanel)
class UMMOUIGuildBonusPanel : public UMMOUIBase
{
public:
    FStringNoInit UI_TITLE_TEXT;
    FStringNoInit UI_PLAYERCOUNT_TEXT;
    FStringNoInit UI_SINGLESUM_TEXT;
    FStringNoInit UI_AGGREGATEAMOUNT_TEXT;
    FStringNoInit UI_DAILYREMAINNINGCOUNT_TEXT;
    FStringNoInit UI_SINGLEQUANTITY_TEXT;
    FStringNoInit UI_TOTALQUANTITY_TEXT;
    FStringNoInit UI_CURQUANTITYCONTENT_TEXT;
    UObject* _AverageBonusConfirmBox;
    UObject* _RandomBonusConfirmBox;
    BYTE _CurType;
    DECLARE_FUNCTION(execSetOccupationFilter)
    {
        P_FINISH;
        extern void PopulateCookedPanel(UMMOUIBase*,const TCHAR*);
        PopulateCookedPanel(this,TEXT("SetOccupationFilter"));
    }
    DECLARE_FUNCTION(execASGuildBonusTab)
    {
        P_GET_INT(Type);
        P_FINISH;
        if(Type>=0 && Type<=255)_CurType=(BYTE)Type;
    }
    DECLARE_CLASS(UMMOUIGuildBonusPanel,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIGuildBonusPanel)
class UMMOUIGuildMatchEnrollViewPanel : public UMMOUIBase
{
public:
    DECLARE_CLASS(UMMOUIGuildMatchEnrollViewPanel,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIGuildMatchEnrollViewPanel)
class UMMOUIGuildMatchKnockoutViewPanel : public UMMOUIBase
{
public:
    DECLARE_CLASS(UMMOUIGuildMatchKnockoutViewPanel,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIGuildMatchKnockoutViewPanel)
class UMMOUIGuildWantedRequestPanel : public UMMOUIBase
{
public:
    DECLARE_CLASS(UMMOUIGuildWantedRequestPanel,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIGuildWantedRequestPanel)
class UMMOUIGuildWantedViewPanel : public UMMOUIBase
{
public:
    INT _CurPageIndex;
    DECLARE_CLASS(UMMOUIGuildWantedViewPanel,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIGuildWantedViewPanel)
class UMMOUIHandbookRune : public UMMOUIBase
{
public:
    INT _CurClass;
    INT _CurType;
    INT _CurIndex;
    INT _CurListSelectedIdx;
    DECLARE_CLASS(UMMOUIHandbookRune,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIHandbookRune)
class UMMOUIHappyHoliday : public UMMOUIBase
{
public:
    DECLARE_CLASS(UMMOUIHappyHoliday,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIHappyHoliday)
class UMMOUIHonorPanel : public UMMOUIBaseSlotContainer
{
public:
    FStringNoInit UI_TEXT_ERRORPUTIN;
    TArrayNoInit<UObject*> _ItemSlot;
    UObject* _ConfirmHpsBtn;
    INT _CurHonorType;
    INT _CurHonorIndex;
    FOperationItemBagPos _ToHonorPos[8];
    UObject* _ConfirmBox;
    DECLARE_CLASS(UMMOUIHonorPanel,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIHonorPanel)
class UMMOUIItemSource : public UMMOUIBaseSlotContainer
{
public:
    DECLARE_CLASS(UMMOUIItemSource,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIItemSource)
class UMMOUIJewelryRefine : public UMMOUIBaseSlotContainer
{
public:
    INT _CacheContainerID;
    INT _CacheSlotID;
    INT _ContainerID;
    INT _SlotID;
    INT _ConsumeItemId;
    INT _ConsumeCount;
    BITFIELD _IsOpenRefine:1;
    UObject* _AttrTxtEffectMc;
    UObject* _PendingAttrTipPanel;
    DECLARE_FUNCTION(execNativeInitLoad)
    {
        P_FINISH;
        extern void PopulateCookedPanel(UMMOUIBase*,const TCHAR*);
        PopulateCookedPanel(this,TEXT("NativeInitLoad"));
    }
    DECLARE_CLASS(UMMOUIJewelryRefine,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIJewelryRefine)
class UMMOUIJewelryRefineClassic : public UMMOUIBaseSlotContainer
{
public:
    INT _CacheContainerID;
    INT _CacheSlotID;
    INT _ContainerID;
    INT _EquipID;
    INT _SlotID;
    UObject* _AttrTxtEffectMc;
    UObject* _PendingAttrTipPanel;
    UObject* _FreeToggle;
    DECLARE_FUNCTION(execNativeInitLoad)
    {
        P_FINISH;
        extern void PopulateCookedPanel(UMMOUIBase*,const TCHAR*);
        PopulateCookedPanel(this,TEXT("NativeInitLoad"));
    }
    DECLARE_CLASS(UMMOUIJewelryRefineClassic,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIJewelryRefineClassic)
class UMMOUIKingRoad : public UMMOUIBaseSlotContainer
{
public:
    INT CurSelectKRChapter;
    INT CurSelectDay;
    DECLARE_CLASS(UMMOUIKingRoad,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIKingRoad)
class UMMOUILeagueMainPanel : public UMMOUIBase
{
public:
    TArrayNoInit<FStringNoInit> UI_TITLE_TEXT;
    FStringNoInit UI_TEXT_CURCAMP;
    TArrayNoInit<FStringNoInit> UI_TEXT_CAMPORPLAYERNAME;
    TArrayNoInit<FStringNoInit> UI_TEXT_PLAYERNUMORSERVERNAME;
    FStringNoInit UI_TEXT_CHANGEPASSWORD;
    TArrayNoInit<FStringNoInit> UI_TEXT_JOINORKICKBTN;
    TArrayNoInit<FStringNoInit> UI_TEXT_CANCELORQUITE;
    DECLARE_CLASS(UMMOUILeagueMainPanel,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUILeagueMainPanel)
class UMMOUILeagueSubPanel : public UMMOUIBase
{
public:
    TArrayNoInit<FStringNoInit> UI_TITLE_TEXT;
    FStringNoInit UI_TEXT_CURCAMP;
    TArrayNoInit<FStringNoInit> UI_TEXT_SETPASSWORD;
    FStringNoInit UI_TEXT_CREATECAMPCOST;
    FStringNoInit UI_BTN_CONFIRM;
    DECLARE_CLASS(UMMOUILeagueSubPanel,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUILeagueSubPanel)
class UMMOUILegionCreatePanel : public UMMOUIBase
{
public:
    FStringNoInit UI_TITLE_TEXT;
    FStringNoInit UI_TEXT_LEAGUENAME;
    FStringNoInit UI_TEXT_LEAGUENAMEINPUTDEFAULT;
    FStringNoInit UI_TEXT_LEAGUENOTIFY;
    FStringNoInit UI_TEXT_LEAGUENOTIFYINPUTDEFAULT;
    FStringNoInit UI_TEXT_COSTMONEY;
    FStringNoInit UI_BTN_CONFIRM;
    FStringNoInit UI_BTN_CANCEL;
    DECLARE_CLASS(UMMOUILegionCreatePanel,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUILegionCreatePanel)
class UMMOUILegionMainPanel : public UMMOUIBase
{
public:
    TArrayNoInit<FStringNoInit> UI_BTN_TABARR;
    FStringNoInit UI_TEXT_LEAGUENOTIFY;
    FStringNoInit UI_TEXT_LEAGUENAME;
    FStringNoInit UI_TEXT_LEAGUELEADER;
    FStringNoInit UI_TEXT_LEAGUEEVENT;
    FStringNoInit UI_BTN_CHANGENOTIFY;
    TArrayNoInit<FStringNoInit> UI_BTN_MEMBERTABARR;
    FStringNoInit UI_TEXT_CHANGENOTITYTITLE;
    FStringNoInit UI_TEXT_CONFIRM;
    FStringNoInit UI_TEXT_CANCEL;
    FStringNoInit UI_TEXT_CHANGENOTITYINPUTDEFAULT;
    FStringNoInit UI_TEXT_PLAYERNAME;
    FStringNoInit UI_BTN_SORTLEVEL;
    FStringNoInit UI_BTN_SORTCAREER;
    FStringNoInit UI_BTN_SORTPOSITION;
    FStringNoInit UI_BTN_QUITE;
    FStringNoInit UI_TEXT_CURONLINEMEMBER;
    FStringNoInit UI_TEXT_MEMBERMAXLIMIT;
    FStringNoInit UI_TEXT_KICKOFFMAXLIMIT;
    FStringNoInit UI_BTN_ACCEPT;
    FStringNoInit UI_BTN_REFUSE;
    DECLARE_CLASS(UMMOUILegionMainPanel,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUILegionMainPanel)
class UMMOUILegionMberOperation : public UMMOUIBase
{
public:
    FStringNoInit UI_TEXT_LegionName;
    FStringNoInit UI_TEXT_PlayerNameTitle;
    FStringNoInit UI_TEXT_LevelTitle;
    FStringNoInit UI_TEXT_CareerTitle;
    FStringNoInit UI_TEXT_PositionTitle;
    TArrayNoInit<FStringNoInit> UI_TEXT_GiftOpTitle;
    FStringNoInit UI_TEXT_GiftBtn;
    FStringNoInit UI_TEXT_OnlineMemberTitle;
    FStringNoInit UI_TEXT_MemberlimitTitle;
    TArrayNoInit<FStringNoInit> UI_TEXT_GiftLeftTitle;
    INT _TotalGiftCnt;
    INT _CurGiftCnt;
    TMap<INT,INT> _MemberGiftMap;
    UObject* _ConfirmBox;
    DECLARE_CLASS(UMMOUILegionMberOperation,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUILegionMberOperation)
class UMMOUILegionViewPanel : public UMMOUIBase
{
public:
    FStringNoInit UI_TITLE_TEXT;
    FStringNoInit UI_TEXT_LEAGUENAME;
    FStringNoInit UI_TEXT_LEAGUELEADER;
    FStringNoInit UI_BTN_SORTMEMBERNUM;
    FStringNoInit UI_BTN_JOIN;
    FStringNoInit UI_TEXT_LEAGUEINFO;
    FStringNoInit UI_TEXT_LEAGUE;
    FStringNoInit UI_TEXT_LEAGUEID;
    FStringNoInit UI_TEXT_LEAGUECREATER;
    FStringNoInit UI_TEXT_LEAGUENOTIFY;
    DECLARE_CLASS(UMMOUILegionViewPanel,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUILegionViewPanel)
class UMMOUILifeCompose : public UMMOUIBaseSlotContainer
{
public:
    TArrayNoInit<FStringNoInit> UI_TITLE_TEXT;
    FStringNoInit UI_TEXT_RECIPETITLE;
    FStringNoInit UI_TEXT_SUSSESSRATE;
    TArrayNoInit<FStringNoInit> UI_TEXT_ADDRATE;
    FStringNoInit UI_BTN_CONFIRM;
    INT MAX_LIFE_CPOS_REQ;
    FOperationItemBagPos _ReqItemBagPos[3];
    UObject* _ItemSlot[3];
    INT _CurFuncType;
    INT _CurFomularID;
    BITFIELD _IsAddSuccessRate:1;
    BITFIELD _IsItemOK:1;
    BITFIELD _IsMoneyOK:1;
    INT _MnyCosts;
    DECLARE_CLASS(UMMOUILifeCompose,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUILifeCompose)
class UMMOUIMafaNoticePanel : public UMMOUIBase
{
public:
    FStringNoInit Tipscolor_VersionItem;
    FStringNoInit VersionUpdateTime;
    FStringNoInit BackGroundUrl;
    FStringNoInit UI_TITLE_TEXT;
    FStringNoInit UI_TIPS_ACTIVATED;
    FStringNoInit UI_TIPS_UNACTIVATEDWITHDAY;
    FStringNoInit UI_TIPS_UNACTIVATED;
    FStringNoInit UI_TEXT_GOTO;
    FStringNoInit UI_TEXT_KNOWMORE;
    TArrayNoInit<FStringNoInit> UI_TEXT_TYPESTRING;
    DECLARE_CLASS(UMMOUIMafaNoticePanel,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIMafaNoticePanel)
class UMMOUIMagicStone : public UMMOUIBase
{
public:
    FStringNoInit UI_TEXT_MAGICSTONEDESC;
    FStringNoInit UI_TEXT_MAGICSTONEPREPARE;
    FStringNoInit UI_TEXT_MAGICSTONETIMEOUT;
    FStringNoInit UI_TEXT_MAGICSTONEKILLNUMTIPS;
    FStringNoInit UI_TEXT_MAGICSTONEGETSTONENUMTIPS;
    INT startSec;
    INT endSec;
    INT factionRedScore;
    INT factionBlueScore;
    INT factionYellowScore;
    INT killNum;
    INT getStoneNum;
    DECLARE_CLASS(UMMOUIMagicStone,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIMagicStone)
class UMMOUIMagicStoneResult : public UMMOUIBase
{
public:
    FStringNoInit UI_TEXT_CURTURNRANK;
    FStringNoInit UI_TEXT_CURRANK;
    FStringNoInit UI_TEXT_GETSCORE;
    FStringNoInit UI_TEXT_TEAMRANK;
    FStringNoInit UI_TEXT_TEAMRANK_TIPS;
    FStringNoInit UI_TEXT_MAXKILL;
    FStringNoInit UI_TEXT_MAXKILL_TIPS;
    FStringNoInit UI_TEXT_MAXGETSTONE;
    FStringNoInit UI_TEXT_MAXGETSTONE_TIPS;
    FStringNoInit UI_TEXT_TEAMCONTRIBUTION;
    FStringNoInit UI_TEXT_TEAMCONTRIBUTION_TIPS;
    FStringNoInit UI_TEXT_CONFIRM;
    DECLARE_CLASS(UMMOUIMagicStoneResult,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIMagicStoneResult)
class UMMOUIMartialRoadMap : public UMMOUIBase
{
public:
    FStringNoInit UI_TITLE_TEXT;
    FStringNoInit UI_TEXT_LIST;
    FStringNoInit UI_TEXT_NOTUNLOCKED;
    FStringNoInit UI_TEXT_ROADMAPRECORDNAME;
    FStringNoInit UI_TEXT_WEAPONRUNE;
    FStringNoInit UI_TEXT_PHYSIQUE;
    FStringNoInit UI_TEXT_ASSISTSETTING;
    FStringNoInit UI_TEXT_SPELLSETTING;
    TArrayNoInit<FStringNoInit> UI_TEXT_SPELLSETTING_CONTENT;
    FStringNoInit UI_TEXT_PROTECTSETTING;
    TArrayNoInit<FStringNoInit> UI_TEXT_PROTECTSETTING_CONTENT;
    FStringNoInit UI_TEXT_EQUIPSKILL;
    FStringNoInit UI_BTN_COVER;
    FStringNoInit UI_BTN_RECORD;
    FStringNoInit UI_BTN_SWITCH;
    FStringNoInit UI_TEXT_SKILLNOTEQUIP;
    FStringNoInit UI_TEXT_PRACTICEITEM;
    FStringNoInit UI_TEXT_PROTECTITEM_LOSSHP;
    FStringNoInit UI_TEXT_PROTECTITEM_REMAINHP;
    FStringNoInit UI_TEXT_PROTECTITEM_REMAINMP;
    FStringNoInit UI_TEXT_OPENLEVEL;
    FStringNoInit UI_TEXT_OPENLEVEL_SKILL;
    FStringNoInit UI_TEXT_NATURALGIFTLEVEL;
    FStringNoInit UI_TEXT_COUNTERMARKACTIVATED;
    FStringNoInit UI_TEXT_COUNTERMARKUNACTIVATED;
    FStringNoInit UI_TEXT_HASNOTWEAPONRUNE;
    FStringNoInit UI_TEXT_HASNOTDOUBLEWEAPONRUNE;
    FStringNoInit UI_TEXT_PHYSIQUEHASSLOTNOTOPEN;
    FStringNoInit UI_TEXT_PHYSIQUEHASSLOTNOTSAVE;
    FStringNoInit UI_TEXT_NOTOPEN;
    FStringNoInit UI_TEXT_NOTACTIVE;
    FStringNoInit UI_TEXT_ACTIVATED;
    FStringNoInit UI_TEXT_NOTSELETCTSPELL;
    TArrayNoInit<FStringNoInit> UI_BTN_DEFAULTRECORDNAME;
    FStringNoInit UI_TEXT_CONFIRMUNLOCKPAGE;
    FStringNoInit UI_RECORDRENAME_TITLE_TEXT;
    FStringNoInit UI_RECORDRENAME_TEXT_CONTENT;
    FStringNoInit UI_RECORDRENAME_TEXT_DEFAULT;
    FStringNoInit UI_RECORDRENAME_ERROR_EMENPTINPUT;
    FStringNoInit UI_RECORDRENAME_ERROR_CENSOREDWORD;
    FStringNoInit UI_TEXT_OUTOFLIMIT;
    FStringNoInit UI_TEXT_PHYSIQUEPROPERTYUNIT;
    FStringNoInit UI_TEXT_CONFIRMCOVERPAGE;
    FStringNoInit UI_TEXT_CONFIRMCOVERWEAPON;
    FStringNoInit UI_TEXT_CONFIRMCOVERWEAPONRUNE;
    FStringNoInit UI_TEXT_CONFIRMCOVERPHYSIQUE;
    FStringNoInit UI_TEXT_CONFIRMCOVERASSSITSPELL;
    FStringNoInit UI_TEXT_CONFIRMCOVERASSSITPROTECT;
    FStringNoInit UI_TEXT_CONFIRMCOVERDRAGONSPIRIT;
    FStringNoInit UI_BTN_COVER_TIPS;
    FStringNoInit UI_BTN_RECORD_TIPS;
    FStringNoInit UI_BTN_CHANGENAME;
    FStringNoInit UI_BTN_WEAPONRUNE_SELECTEDTIPS;
    FStringNoInit UI_BTN_WEAPONRUNE_NOTSELECTEDTIPS;
    FStringNoInit UI_TEXT_OPENFUNCTIONNEED;
    INT TotalPageCnt;
    INT CoverWeaponRunePackCost;
    INT CoverPhysiqueRecord;
    INT CoverDragonSpiritPerSlot;
    TArrayNoInit<BYTE> UnlockPageCostCfg;
    DECLARE_CLASS(UMMOUIMartialRoadMap,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIMartialRoadMap)
class UMMOUIMilitaryOrders : public UMMOUIBase
{
public:
    FStringNoInit UI_TITLE_TEXT;
    TArrayNoInit<FStringNoInit> UI_BTN_TAB;
    TArrayNoInit<FStringNoInit> UI_TEXT_TERMTIMEREMAINING;
    FStringNoInit UI_TEXT_BESTAWARD;
    TArrayNoInit<FStringNoInit> UI_BTN_BUYMILITARYORDERS;
    FStringNoInit UI_BTN_BUYMILITARYSERVICE;
    FStringNoInit UI_BTN_BUYMILITARYSERVICESMALL;
    FStringNoInit UI_TEXT_OPENBUYTIME;
    FStringNoInit UI_TEXT_MILITARYORDERSAWARD;
    FStringNoInit UI_TEXT_MILITARYSERVICEAWARD;
    TArrayNoInit<FStringNoInit> UI_TEXT_MILITARYORDERSVALUE;
    FStringNoInit UI_TEXT_MILITARYORDERSEXTRAVALUE;
    FStringNoInit UI_BTN_GETALLAWARD;
    FStringNoInit UI_BTN_NOAWARD;
    TArrayNoInit<FStringNoInit> UI_TEXT_MISSIONSTATE;
    FStringNoInit UI_TEXT_ACTIVEINCREATE;
    FStringNoInit UI_TEXT_CANBOUGHTTIME;
    FStringNoInit UI_TEXT_NODETIPS;
    FStringNoInit UI_TEXT_BUYMILITARYORDERSCONFIRM;
    TArrayNoInit<FStringNoInit> UI_TEXT_BUYMILITARYSERVICECONFIRM;
    FStringNoInit UI_ERROR_BUYMILITARYORDERSFIRST;
    FStringNoInit UI_TIPS_CURRENTMILITARYORDERSVALUE;
    TArrayNoInit<INT> BuyMilitaryServiceCost;
    BYTE ADVMeshRotDir;
    UObject* ADVMeshActor;
    BITFIELD bFirstShow:1;
    FStringNoInit AvatarPath;
    FLOAT AvatarDrawScale;
    FVector AvatarRotation;
    DECLARE_CLASS(UMMOUIMilitaryOrders,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIMilitaryOrders)
class UMMOUIMirBible : public UMMOUIBase
{
public:
    FStringNoInit UI_TEXT_MYYUANBAO;
    FStringNoInit UI_BTN_BUY_YUANBAO;
    FStringNoInit UI_TEXT_CONFIRMUNLOCKADVANCEAWARD;
    DECLARE_CLASS(UMMOUIMirBible,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIMirBible)
class UMMOUIModifyFace : public UMMOUIBase
{
public:
    UObject* ConfirmMsgBox;
    DECLARE_CLASS(UMMOUIModifyFace,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIModifyFace)
class UMMOUIMonthlyCard : public UMMOUIBase
{
public:
    FStringNoInit UI_TITLE_TEXT;
    FStringNoInit UI_TEXT_REMAININGTIME;
    FStringNoInit UI_TEXT_NOTACTIVE;
    FStringNoInit UI_BTN_SWITCHCARD;
    FStringNoInit UI_TEXT_RENEWEDAUTOMATICALLY;
    FStringNoInit UI_BTN_SIGNIN;
    FStringNoInit UI_BTN_TOKENZSY;
    FStringNoInit UI_BTN_BUY;
    FStringNoInit UI_TEXT_MYYUANBAO;
    FStringNoInit UI_BTN_BUYYUANBAO;
    FStringNoInit UI_TEXT_CONFIRMCHANGECARDTYPE;
    FStringNoInit UI_TEXT_EXPIRATIONDATE;
    FStringNoInit UI_BTN_CANCELCARD;
    FStringNoInit UI_TEXT_ACTIVEDCARD;
    INT _CurSelectType;
    UObject* _ConfirmBox;
    DECLARE_CLASS(UMMOUIMonthlyCard,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIMonthlyCard)
class UMMOUIOptionalGift : public UMMOUIBaseSlotContainer
{
public:
    DECLARE_CLASS(UMMOUIOptionalGift,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIOptionalGift)
class UMMOUIPhysiqueRemake : public UMMOUIBase
{
public:
    BYTE _PanelState;
    FStringNoInit UI_TITLE_TEXT;
    TArrayNoInit<FStringNoInit> UI_BTN_TAB;
    TArrayNoInit<FStringNoInit> UI_BTN_APPLY;
    TArrayNoInit<FStringNoInit> UI_TEXT_COSTTITLE;
    FStringNoInit UI_TITLE_FRAME;
    FStringNoInit UI_BTN_CHANGENAME;
    FStringNoInit UI_BTN_REPLACE;
    FStringNoInit UI_TEXT_ATTACKPROPERTY;
    FStringNoInit UI_TEXT_DEFENCEPROPERTY;
    FStringNoInit UI_TEXT_CHECKNEEDLOCK;
    TArrayNoInit<FStringNoInit> UI_BTN_RECORD;
    FStringNoInit UI_TEXT_NOITEM;
    FStringNoInit UI_BTNTIPS_CHANGENAME;
    FStringNoInit UI_RECORDRENAME_TITLE_TEXT;
    FStringNoInit UI_TEXT_FRAMECONTENT;
    FStringNoInit UI_RECORDRENAME_TEXT_CONTENT;
    FStringNoInit UI_RECORDRENAME_TEXT_DEFAULT;
    FStringNoInit UI_RECORDRENAME_ERROR_EMENPTINPUT;
    FStringNoInit UI_RECORDRENAME_ERROR_CENSOREDWORD;
    FStringNoInit UI_TEXT_UNLOCKWHENACTIVATED;
    FStringNoInit UI_TEXT_ACTIVATED;
    FStringNoInit UI_TEXT_TOTALSUM;
    FStringNoInit UI_TEXT_OUTOFLIMIT;
    FStringNoInit UI_TEXT_NORECORD;
    FStringNoInit UI_TEXT_CONFIRMBUYRECORDPAGE;
    FStringNoInit BreakThroughSucessEffect;
    FStringNoInit WashSucessEffect;
    FStringNoInit WashSucessBigEffect;
    INT CurOperatePart;
    INT CurOperateTab;
    INT CurOperateRecordIdx;
    INT WashType;
    INT WashLockSlotIdx;
    UObject* _ConfirmBox;
    UObject* ParticleEffectMC;
    DECLARE_CLASS(UMMOUIPhysiqueRemake,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIPhysiqueRemake)
class UMMOUIPickupLog : public UMMOUIBase
{
public:
    DECLARE_CLASS(UMMOUIPickupLog,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIPickupLog)
class UMMOUIPrivatePolicyPanel : public UMMOUIBase
{
public:
    DECLARE_CLASS(UMMOUIPrivatePolicyPanel,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIPrivatePolicyPanel)
class UMMOUIPropose : public UMMOUIBaseSlotContainer
{
public:
    TArrayNoInit<FStringNoInit> UI_TITLE_TEXT;
    TArrayNoInit<FStringNoInit> UI_TEXT_INFO;
    FStringNoInit UI_TEXT_DESC;
    FStringNoInit UI_TEXT_SUITOR;
    FStringNoInit UI_TEXT_INTENDED;
    FStringNoInit UI_LABEL_CANCEL;
    FStringNoInit UI_LABEL_LOCK;
    FStringNoInit UI_LABEL_IDO;
    FStringNoInit UI_TEXT_NOTICE;
    TArrayNoInit<BYTE> CostMoney;
    INT putInConID;
    INT putInSlotID;
    DECLARE_CLASS(UMMOUIPropose,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIPropose)
class UMMOUIPVPWrestle : public UMMOUIBase
{
public:
    FStringNoInit UI_TITLE_TEXT;
    FStringNoInit UI_TEXT_PERSONALINFO;
    FStringNoInit UI_TEXT_DAILYAWARD;
    FStringNoInit UI_TEXT_QUARTERLYAWARD;
    FStringNoInit UI_TEXT_TITLE_PROFESSION;
    FStringNoInit UI_TEXT_TITLE_PLAYERNAME;
    FStringNoInit UI_TEXT_TITLE_LEVEL;
    FStringNoInit UI_TEXT_TITLE_POWER;
    FStringNoInit UI_TEXT_TITLE_SCORE;
    FStringNoInit UI_BTN_REFRESH;
    FStringNoInit UI_TEXT_CURRANK;
    FStringNoInit UI_TEXT_CURSCORE;
    FStringNoInit UI_TEXT_HISMAXRANK;
    FStringNoInit UI_TEXT_REMAININGTIME;
    FStringNoInit UI_TEXT_CHALLENGECOUNT;
    FStringNoInit UI_TEXT_CHALLENGECOUNTDOWN;
    FStringNoInit UI_TEXT_CHALLENGECDOVER;
    FStringNoInit UI_BTN_CHALLENGE;
    FStringNoInit UI_BTN_SWEEP;
    FStringNoInit UI_TEXT_NOTONLIST;
    FStringNoInit UI_TEXT_DAY;
    FStringNoInit UI_TEXT_HOUR;
    FStringNoInit UI_TEXT_MIN;
    FStringNoInit UI_TEXT_SEC;
    FStringNoInit UI_TEXT_SEASONOVER;
    TArrayNoInit<FStringNoInit> UI_TITLE_SUBTEXT;
    FStringNoInit UI_TEXT_TITLE_RANK;
    FStringNoInit UI_TEXT_TITLE_AWARD;
    FStringNoInit UI_TEXT_AWRADRANK;
    DECLARE_FUNCTION(execInitTotemGlowColor)
    {
        P_FINISH;
        extern void PopulateCookedPanel(UMMOUIBase*,const TCHAR*);
        PopulateCookedPanel(this,TEXT("InitTotemGlowColor"));
    }
    DECLARE_CLASS(UMMOUIPVPWrestle,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIPVPWrestle)
class UMMOUIRechargeMonthly : public UMMOUIBase
{
public:
    INT _CurSelectType;
    UObject* _ConfirmBox;
    FStringNoInit UI_TEXT_NOTICE;
    TArrayNoInit<FStringNoInit> UI_TEXT_MONTHLYCARDCOST;
    FStringNoInit UI_BTN_BUYYUANBAO;
    TArrayNoInit<FStringNoInit> UI_BTN_BUYMONTHLYCARD;
    TArrayNoInit<FStringNoInit> UI_TEXT_EXPLAIN;
    DECLARE_CLASS(UMMOUIRechargeMonthly,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIRechargeMonthly)
class UMMOUIRecyclePanel : public UMMOUIBaseSlotContainer
{
public:
    BYTE TabType;
    INT maxPage;
    INT curPage;
    UObject* _RecycleTipPanel;
    TArrayNoInit<BYTE> recycleList;
    DECLARE_FUNCTION(execNativeInitLoad)
    {
        P_FINISH;
        extern void PopulateCookedPanel(UMMOUIBase*,const TCHAR*);
        PopulateCookedPanel(this,TEXT("NativeInitLoad"));
    }
    DECLARE_CLASS(UMMOUIRecyclePanel,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIRecyclePanel)
class UMMOUIRecyclePreviewPanel : public UMMOUIBaseSlotContainer
{
public:
    INT _PanelType;
    DECLARE_CLASS(UMMOUIRecyclePreviewPanel,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIRecyclePreviewPanel)
class UMMOUIRecycleRecordPanel : public UMMOUIBaseSlotContainer
{
public:
    DECLARE_CLASS(UMMOUIRecycleRecordPanel,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIRecycleRecordPanel)
class UMMOUIRiftEntrance : public UMMOUIBaseSlotContainer
{
public:
    FStringNoInit UI_TITLE_TEXT;
    FStringNoInit UI_TEXT_CHANLLENGESCORE;
    FStringNoInit UI_TEXT_CHANLLENGESTATE;
    FStringNoInit UI_TEXT_CHANLLENGEDIFF;
    FStringNoInit UI_TEXT_AWARDPREVIEW;
    TArrayNoInit<FStringNoInit> UI_BTN_CHANLLENGE;
    TArrayNoInit<INT> _IdtfStoneIds;
    FOperationItemBagPos _EntranceItem;
    INT _CurFuncType;
    BITFIELD _IsItemOK:1;
    UObject* _EntranceItemSlot;
    DECLARE_CLASS(UMMOUIRiftEntrance,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIRiftEntrance)
class UMMOUIRiftInfo : public UMMOUIBase
{
public:
    FStringNoInit UI_TEXT_CHANLLENGEPERCENT;
    INT PanelWidth;
    INT PanelHeight;
    DECLARE_CLASS(UMMOUIRiftInfo,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIRiftInfo)
class UMMOUIRiftSummary : public UMMOUIBaseSlotContainer
{
public:
    FStringNoInit UI_TITLE_TEXT;
    FStringNoInit UI_TEXT_FINALSCORE;
    FStringNoInit UI_TEXT_CHANLLENGESCORE;
    FStringNoInit UI_TEXT_CHANLLENGECOSTTIME;
    FStringNoInit UI_BTN_LEAVE;
    DECLARE_CLASS(UMMOUIRiftSummary,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIRiftSummary)
class UMMOUISabacApexMatchInfo : public UMMOUIBase
{
public:
    TArrayNoInit<FStringNoInit> UI_TITLE_TEXT;
    FStringNoInit UI_TEXT_LEAGUERANK;
    FStringNoInit UI_TEXT_LEAGUENAME;
    FStringNoInit UI_TEXT_LEAGUESCORE;
    FStringNoInit UI_TEXT_LEAGUEKILLCOUNT;
    FStringNoInit UI_TEXT_MYLEAGUE;
    FStringNoInit UI_TEXT_LEAGUERACETIME;
    FStringNoInit UI_TEXT_LEAGUERACEBOSS;
    INT m_nCurOpenType;
    DECLARE_CLASS(UMMOUISabacApexMatchInfo,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUISabacApexMatchInfo)
class UMMOUISabacApexSeasonRank : public UMMOUIBase
{
public:
    FStringNoInit UI_TITLE_TEXT;
    FStringNoInit UI_TEXT_LEAGUERANK;
    FStringNoInit UI_TEXT_LEAGUENAME;
    FStringNoInit UI_TEXT_LEAGUELEADER;
    FStringNoInit UI_TEXT_LEAGUEOCCUPYNUM;
    FStringNoInit UI_TEXT_LEAGUEWINNUM;
    FStringNoInit UI_TEXT_LEAGUESCORE;
    FStringNoInit UI_TEXT_LEAGUESTATE;
    FStringNoInit UI_TEXT_MYCURRANK;
    TArrayNoInit<FStringNoInit> UI_BTN_RANKTYPEARR;
    DECLARE_CLASS(UMMOUISabacApexSeasonRank,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUISabacApexSeasonRank)
class UMMOUISabacNoticeViewPanel : public UMMOUIBase
{
public:
    INT _CurPageIndex;
    DECLARE_CLASS(UMMOUISabacNoticeViewPanel,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUISabacNoticeViewPanel)
class UMMOUIShura3V3KnockoutMatch : public UMMOUIBase
{
public:
    FStringNoInit UI_TITLE_TEXT;
    FStringNoInit UI_TEXT_GROUP;
    FStringNoInit UI_TEXT_NOTSTART;
    FStringNoInit UI_TEXT_THIRDPLACE;
    FStringNoInit UI_TEXT_FOURTHPLACE;
    FStringNoInit UI_TEXT_FINALCHAMPOINSHIP;
    FStringNoInit UI_TEXT_THIRDPLACEMATCH;
    TArrayNoInit<FStringNoInit> UI_BUTTON_TAB;
    FLOAT QueryMessageCD;
    DECLARE_CLASS(UMMOUIShura3V3KnockoutMatch,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIShura3V3KnockoutMatch)
class UMMOUIShura3V3QualifyingMatch : public UMMOUIBase
{
public:
    FStringNoInit UI_TITLE_TEXT;
    FStringNoInit UI_TEXT_TITLE_RANK;
    FStringNoInit UI_TEXT_TITLE_TEAMNAME;
    FStringNoInit UI_TEXT_TITLE_KILLCOUNT;
    FStringNoInit UI_TEXT_TITLE_SCORE;
    FStringNoInit UI_TEXT_MYTEAM;
    FLOAT QueryMessageCD;
    DECLARE_CLASS(UMMOUIShura3V3QualifyingMatch,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIShura3V3QualifyingMatch)
class UMMOUISoulStone : public UMMOUIBaseSlotContainer
{
public:
    INT _SlotType;
    INT _OperateType;
    TArrayNoInit<FStringNoInit> UI_TITLE_TEXT;
    FStringNoInit UI_TEXT_CHANGE;
    FStringNoInit UI_TEXT_ACTIVATE;
    TArrayNoInit<FStringNoInit> UI_BTN_TEXT;
    FStringNoInit UI_TEXT_LEVEL;
    FStringNoInit UI_TEXT_NOTACTIVATE;
    FStringNoInit UI_TEXT_COSTCONTENT;
    FStringNoInit UI_TEXT_ACTIVATECOST;
    FStringNoInit UI_TEXT_EQUIPED;
    FStringNoInit UI_ERRORTEXT_NEEDSELECTEDONE;
    FStringNoInit UI_ERRORTEXT_MAXLEVEL;
    DECLARE_CLASS(UMMOUISoulStone,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUISoulStone)
class UMMOUISubmitItem : public UMMOUIBaseSlotContainer
{
public:
    TArrayNoInit<FStringNoInit> UI_TEXT_TITLE;
    FStringNoInit UI_TEXT_BINDSOULDES;
    FStringNoInit UI_TEXT_UNBINDSOULDES;
    FStringNoInit UI_TEXT_FASTMAIL;
    FStringNoInit UI_TEXT_EXCHANGEITEM;
    FStringNoInit UI_TEXT_EXCHANGEITEM_RESULT;
    FStringNoInit UI_TEXT_ARMORLVUP;
    FStringNoInit UI_TEXT_JewelryDecompose;
    FStringNoInit UI_TEXT_JewelryDecomposeExtraInfo;
    TArrayNoInit<FStringNoInit> UI_TEXT_ITEMCOMPOSE;
    FStringNoInit UI_ERROR_TEXT_NEED3EMPTYBAGSLOT;
    INT _CurOperateType;
    FOperationItemBagPos _SubmitItem;
    INT _SubmitItemID;
    TArrayNoInit<INT> _SubmitItemIDArray;
    TArrayNoInit<INT> _SubmitItemCntArray;
    INT _MnyCostsForSubmitItem;
    BITFIELD _IsMoneyOK:1;
    BITFIELD _IsItemOK:1;
    UObject* _ConfirmBox;
    UObject* _SunmitItemSlot;
    UObject* _ValueAmount;
    DECLARE_FUNCTION(execSetLocalizationData)
    {
        P_FINISH;
        extern void PopulateCookedPanel(UMMOUIBase*,const TCHAR*);
        PopulateCookedPanel(this,TEXT("SetLocalizationData"));
    }
    DECLARE_CLASS(UMMOUISubmitItem,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUISubmitItem)
class UMMOUISwornBrotherCreate : public UMMOUIBaseSlotContainer
{
public:
    DECLARE_CLASS(UMMOUISwornBrotherCreate,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUISwornBrotherCreate)
class UMMOUISwornBrotherMain : public UMMOUIBaseSlotContainer
{
public:
    UObject* SwornUILevel;
    UObject* _SwornActor;
    TArrayNoInit<UObject*> _CaptureActors;
    INT _CurActorIdx;
    TArrayNoInit<INT> _FlagList;
    UObject* _SwornTipPanel;
    DECLARE_CLASS(UMMOUISwornBrotherMain,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUISwornBrotherMain)
class UMMOUISwornBrotherRecruit : public UMMOUIBaseSlotContainer
{
public:
    DECLARE_FUNCTION(execNativeInitLoad)
    {
        P_FINISH;
        extern void PopulateCookedPanel(UMMOUIBase*,const TCHAR*);
        PopulateCookedPanel(this,TEXT("NativeInitLoad"));
    }
    DECLARE_CLASS(UMMOUISwornBrotherRecruit,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUISwornBrotherRecruit)
class UMMOUISwornBrotherSearch : public UMMOUIBaseSlotContainer
{
public:
    DECLARE_CLASS(UMMOUISwornBrotherSearch,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUISwornBrotherSearch)
class UMMOUISwornFlagPanel : public UMMOUIBaseSlotContainer
{
public:
    TArrayNoInit<INT> ContainerList;
    TArrayNoInit<INT> SlotList;
    INT CurFlagID;
    BYTE SwornFlagType;
    DECLARE_FUNCTION(execNativeInitLoad)
    {
        P_FINISH;
        extern void PopulateCookedPanel(UMMOUIBase*,const TCHAR*);
        PopulateCookedPanel(this,TEXT("NativeInitLoad"));
    }
    DECLARE_CLASS(UMMOUISwornFlagPanel,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUISwornFlagPanel)
class UMMOUITowerPanel : public UMMOUIBaseSlotContainer
{
public:
    UObject* _TowerAwardTipPanel;
    DECLARE_CLASS(UMMOUITowerPanel,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUITowerPanel)
class UMMOUITransformRing : public UMMOUIBaseSlotContainer
{
public:
    TArrayNoInit<FStringNoInit> UI_TITLE_TEXT;
    FStringNoInit UI_TEXT_SOURCEITEMDESC;
    FStringNoInit UI_TEXT_DESTITEMDESC;
    FStringNoInit UI_TEXT_CONFIRM;
    TArrayNoInit<BYTE> CostItem;
    INT SourceSlotID;
    INT DestSlotID;
    DECLARE_CLASS(UMMOUITransformRing,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUITransformRing)
class UMMOUIUnrealWing : public UMMOUIBaseSlotContainer
{
public:
    FStringNoInit UI_TITLE_TEXT;
    FStringNoInit UI_TEXT_WINGPROPERTY;
    FStringNoInit UI_TEXT_WINGPOWER;
    FStringNoInit UI_BTN_UPGRADE;
    FStringNoInit UI_TEXT_TOTALWINGPOWER;
    FStringNoInit UI_BTN_SHOWSETTING;
    FStringNoInit UI_TEXT_WING;
    FStringNoInit UI_BTN_SHOWALL;
    FStringNoInit UI_BTN_SHOWOWNER;
    BYTE WingMeshRotDir;
    UObject* WingMeshActor;
    DECLARE_CLASS(UMMOUIUnrealWing,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIUnrealWing)
class UMMOUIUpgradeGreen : public UMMOUIBaseSlotContainer
{
public:
    FStringNoInit _LvUpEquipType;
    FStringNoInit _ServerEquipTypeStr;
    UObject* _ToOpEquipSlot;
    FOperationItemBagPos _ToOpEquip;
    TArrayNoInit<INT> _CurCnsmItems;
    BITFIELD _IsMnyOK:1;
    BITFIELD _IsCsumOK:1;
    DECLARE_CLASS(UMMOUIUpgradeGreen,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIUpgradeGreen)
class UMMOUIWantedList : public UMMOUIBase
{
public:
    FStringNoInit UI_TEXT_TITLEWANTEDDESC;
    FStringNoInit UI_TEXT_TITLEWANTEDNAME;
    TArrayNoInit<BYTE> UI_TEXT_WANTEDLISTDESC;
    FStringNoInit UI_TEXT_WANTEDLISTDEFAULTNAME;
    DECLARE_CLASS(UMMOUIWantedList,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIWantedList)
class UMMOUIWeaponBless : public UMMOUIBaseSlotContainer
{
public:
    FStringNoInit UI_TITLE_TEXT;
    FStringNoInit UI_NOTICE_TEXT;
    FStringNoInit UI_BTN_CONFIRM;
    INT WEAPON_BLESS_CONSUME_ITEM_ID;
    INT _CurConsumeItemTemplateID;
    INT _CurConsumeItemCnt;
    UObject* _WeaponSlotMc;
    UObject* _ConsumeItemSlotMc;
    UObject* _ConfirmBlessBtn;
    FOperationItemBagPos _ToOpWeapon;
    UObject* _ConfirmBox;
    DECLARE_CLASS(UMMOUIWeaponBless,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIWeaponBless)
class UMMOUIWeaponPropertyRplc : public UMMOUIBaseSlotContainer
{
public:
    UObject* _ConfirmBox;
    FOperationItemBagPos _ToOpWeapon;
    FOperationItemBagPos _ToMaterialPos;
    UObject* _EquipSlotMc;
    UObject* _ItemslotMc;
    UObject* _ConfirmBtn;
    UObject* _ReplaceBtn;
    TArrayNoInit<INT> _CurWeaponProperty;
    TArrayNoInit<INT> _CurRplcWeaponProperty;
    INT _CurConsumeItemTemplateID;
    BITFIELD bShowMsgBox:1;
    DECLARE_CLASS(UMMOUIWeaponPropertyRplc,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIWeaponPropertyRplc)
class UMMOUIWeaponSkillInherit : public UMMOUIBaseSlotContainer
{
public:
    INT _WeaponSkillInheritCusmCnt;
    INT _WeaponSkillInheritMnyCost;
    INT _CurConsumeItemTemplateID;
    UObject* _WeaponNhrtFromSlotMc;
    UObject* _WeaponNhrtToSlotMc;
    UObject* _ConsumeItemSlotMc;
    UObject* _ConfirmInheritWSkillBtn;
    FOperationItemBagPos _NhrtFromWeapon;
    FOperationItemBagPos _NhrtToWeapon;
    UObject* _ConfirmBox;
    DECLARE_CLASS(UMMOUIWeaponSkillInherit,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIWeaponSkillInherit)
class UMMOUIWeaponSkillSwitch : public UMMOUIBaseSlotContainer
{
public:
    UObject* _McWeaponSkillSwitch;
    UObject* _ConfirmBox;
    FOperationItemBagPos _ToOpWeapon;
    DECLARE_CLASS(UMMOUIWeaponSkillSwitch,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIWeaponSkillSwitch)
class UMMOUIWeaponUpgrade : public UMMOUIBaseSlotContainer
{
public:
    TArrayNoInit<FStringNoInit> UI_TITLE_TEXT;
    FStringNoInit UI_TEXT_FRAMEUPTITLE;
    FStringNoInit UI_TEXT_FRAMEUPDESC;
    FStringNoInit UI_TEXT_FRAMEDOWNTITLE;
    FStringNoInit UI_TEXT_FRAMEDOWNDESC;
    FStringNoInit UI_BTN_UPGRADE;
    FStringNoInit UI_TEXT_SUCCESSTIMES;
    FStringNoInit UI_TEXT_UPGRADEFAILDESC;
    INT MAX_WepnUpgdSacrifice;
    INT MAX_WepnUpgdSacrificeEx;
    FOperationItemBagPos _ItemSlotBagPos[12];
    UObject* _ItemSlot[12];
    INT _IsAdvanceMode;
    INT _CnsmIDForWpUpgradeAdv;
    INT _CnsmCntForWpUpgradeAdv;
    INT _MnyCostsForWpUpgradeAdv;
    BITFIELD _IsMoneyOK:1;
    BITFIELD _IsCnsmOK:1;
    BITFIELD _IsSacrificeOK:1;
    UObject* _ConfirmBox;
    DECLARE_CLASS(UMMOUIWeaponUpgrade,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIWeaponUpgrade)
class UMMOUIWeddingBanquet : public UMMOUIBase
{
public:
    FStringNoInit UI_TEXT_TITLE;
    FStringNoInit UI_TEXT_ROOMSETTING;
    FStringNoInit UI_LABEL_NOTNEEDPASSWORD;
    FStringNoInit UI_LABEL_NEEDPASSWORD;
    FStringNoInit UI_TEXT_INPUTPASSWORD;
    FStringNoInit UI_LABEL_CHANGEPASSWORD;
    FStringNoInit UI_TEXT_BLACKLISTSETTING;
    FStringNoInit UI_LABEL_INPUTBLACKLIST;
    FStringNoInit UI_LABEL_REMOVEBLACKLIST;
    FStringNoInit UI_TEXT_ROOMKICK;
    FStringNoInit UI_LABEL_KICK;
    FStringNoInit UI_TITLE_INPUT_ADDBLACKLIST;
    FStringNoInit UI_TEXT_INPUT_ADDBLACKLIST;
    FStringNoInit UI_TITLE_INPUT_REMOVEBLACKLIST;
    FStringNoInit UI_TEXT_INPUT_REMOVEBLACKLIST;
    FStringNoInit UI_TITLE_INPUT_KICKPLAYER;
    FStringNoInit UI_TEXT_INPUT_KICKPLAYER;
    FStringNoInit UI_ERROR_INPUTVALIDPLAYERNAME;
    FStringNoInit UI_TITLE_INPUT_PASSWORD;
    FStringNoInit UI_TEXT_INPUT_PASSWORD;
    FStringNoInit UI_ERROR_INPUTVALIDPASSWORD;
    DECLARE_CLASS(UMMOUIWeddingBanquet,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIWeddingBanquet)
class UMMOUIWeeklyPreferences : public UMMOUIBase
{
public:
    TArrayNoInit<FStringNoInit> UI_TEXT_DESC;
    FStringNoInit UI_TEXT_RESETTIME;
    FStringNoInit UI_BTN_BUYYUANBAO;
    DECLARE_CLASS(UMMOUIWeeklyPreferences,UMMOUIBase,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIWeeklyPreferences)
class UMMOUIWepnUpgradeAgain : public UMMOUIBaseSlotContainer
{
public:
    FStringNoInit UI_TITLE_TEXT;
    BITFIELD _IsCsumOK:1;
    BITFIELD _IsMoneyOK:1;
    INT _MnyCosts;
    INT _CsumItemID;
    INT _CsumItemCnt;
    FOperationItemBagPos _ItemSlotBagPos[3];
    UObject* _ItemSlot[3];
    DECLARE_CLASS(UMMOUIWepnUpgradeAgain,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIWepnUpgradeAgain)
class UMMOUIWepnUpgradeSummit : public UMMOUIBaseSlotContainer
{
public:
    BITFIELD _IsMoneyOK:1;
    INT _MnyCosts;
    FOperationItemBagPos _ItemSlotBagPos[3];
    UObject* _ItemSlot[3];
    DECLARE_CLASS(UMMOUIWepnUpgradeSummit,UMMOUIBaseSlotContainer,CLASS_Config,MMOGame)
};
IMPLEMENT_CLASS(UMMOUIWepnUpgradeSummit)
class UPlayerActionEx_AutoMoveTo : public UPlayerActionEx_Base
{
public:
    FVector Destination;
    FVector CalDestination;
    FLOAT MaxMovedTime;
    BITFIELD needAStarSearch:1;
    BITFIELD CheckCanMove:1;
    BITFIELD bRunOrWalk:1;
    BITFIELD bCrossJudge:1;
    FLOAT CurrentTime;
    FLOAT CheckCanMoveDelay;
    FLOAT distanceOffset;
    DECLARE_CLASS(UPlayerActionEx_AutoMoveTo,UPlayerActionEx_Base,0,MMOGame)
};
IMPLEMENT_CLASS(UPlayerActionEx_AutoMoveTo)
static void RegisterCookedMMOClasses()
{
    UAbilityEquipMeshExchangeComponent::StaticClass();
    UAbilityRoleMountComponent::StaticClass();
    UItemSlotActionListener_ItemTradeLock::StaticClass();
    UItemSlotActionListener_ItemTradeUnlock::StaticClass();
    UMMORTRoom::StaticClass();
    UMMOUIArmsSpiritExtractPanel::StaticClass();
    UMMOUIArmsSpiritInjectPanel::StaticClass();
    UMMOUIArmsSpiritRefinePanel::StaticClass();
    UMMOUIArmsSpiritTenRefinePanel::StaticClass();
    UMMOUIBattleChickenResult::StaticClass();
    UMMOUIBattleRoyaleResult::StaticClass();
    UMMOUIBattleRoyaleState::StaticClass();
    UMMOUIBattleRoyaleWait::StaticClass();
    UMMOUIComposeNew::StaticClass();
    UMMOUIComposeNewNew::StaticClass();
    UMMOUIConsign::StaticClass();
    UMMOUICQPower::StaticClass();
    UMMOUIDailyActivityEntrace::StaticClass();
    UMMOUIDailyReward::StaticClass();
    UMMOUIDailySignInEx::StaticClass();
    UMMOUIDaoYuSettingPanel::StaticClass();
    UMMOUIDaoYuTipsPanel::StaticClass();
    UMMOUIDecomposeSettings::StaticClass();
    UMMOUIDouyinPromotion::StaticClass();
    AMMOUIEffectActor::StaticClass();
    UMMOUIEquipRefineAttr::StaticClass();
    UMMOUIEquipSkill::StaticClass();
    UMMOUIEquipSocketAdd::StaticClass();
    UMMOUIEquipSocketInherit::StaticClass();
    UMMOUIEquipSocketMake::StaticClass();
    UMMOUIEquipSocketRfin::StaticClass();
    UMMOUIEquipSocketRplc::StaticClass();
    UMMOUIEquipTopGradeAttrRefine::StaticClass();
    UMMOUIEquipUpgdReset::StaticClass();
    UMMOUIEquipUpgrade::StaticClass();
    UMMOUIEquipUpgradeNhrt::StaticClass();
    UMMOUIExpBooster::StaticClass();
    UMMOUIExpBoosterClassic::StaticClass();
    UMMOUIFollowWeChatPanel::StaticClass();
    UMMOUIFollowWeChatPanel2::StaticClass();
    UMMOUIGameSettingPanel::StaticClass();
    UMMOUIGemCompose::StaticClass();
    UMMOUIGiftPackage::StaticClass();
    UMMOUIGMMConsign::StaticClass();
    UMMOUIGrowUpPanel::StaticClass();
    UMMOUIGuildBonusPanel::StaticClass();
    {static FNativeFunctionLookup methods[]={
        MAP_NATIVE(UMMOUIGuildBonusPanel, execSetOccupationFilter)
        MAP_NATIVE(UMMOUIGuildBonusPanel, execASGuildBonusTab)
        {NULL,NULL}};
     GNativeLookupFuncs.Set(FName("MMOUIGuildBonusPanel"),methods);}
    UMMOUIGuildMatchEnrollViewPanel::StaticClass();
    UMMOUIGuildMatchKnockoutViewPanel::StaticClass();
    UMMOUIGuildWantedRequestPanel::StaticClass();
    UMMOUIGuildWantedViewPanel::StaticClass();
    UMMOUIHandbookRune::StaticClass();
    UMMOUIHappyHoliday::StaticClass();
    UMMOUIHonorPanel::StaticClass();
    UMMOUIItemSource::StaticClass();
    UMMOUIJewelryRefine::StaticClass();
    {static FNativeFunctionLookup methods[]={
        MAP_NATIVE(UMMOUIJewelryRefine, execNativeInitLoad)
        {NULL,NULL}};
     GNativeLookupFuncs.Set(FName("MMOUIJewelryRefine"),methods);}
    UMMOUIJewelryRefineClassic::StaticClass();
    {static FNativeFunctionLookup methods[]={
        MAP_NATIVE(UMMOUIJewelryRefineClassic, execNativeInitLoad)
        {NULL,NULL}};
     GNativeLookupFuncs.Set(FName("MMOUIJewelryRefineClassic"),methods);}
    UMMOUIKingRoad::StaticClass();
    UMMOUILeagueMainPanel::StaticClass();
    UMMOUILeagueSubPanel::StaticClass();
    UMMOUILegionCreatePanel::StaticClass();
    UMMOUILegionMainPanel::StaticClass();
    UMMOUILegionMberOperation::StaticClass();
    UMMOUILegionViewPanel::StaticClass();
    UMMOUILifeCompose::StaticClass();
    UMMOUIMafaNoticePanel::StaticClass();
    UMMOUIMagicStone::StaticClass();
    UMMOUIMagicStoneResult::StaticClass();
    UMMOUIMartialRoadMap::StaticClass();
    UMMOUIMilitaryOrders::StaticClass();
    UMMOUIMirBible::StaticClass();
    UMMOUIModifyFace::StaticClass();
    UMMOUIMonthlyCard::StaticClass();
    UMMOUIOptionalGift::StaticClass();
    UMMOUIPhysiqueRemake::StaticClass();
    UMMOUIPickupLog::StaticClass();
    UMMOUIPrivatePolicyPanel::StaticClass();
    UMMOUIPropose::StaticClass();
    UMMOUIPVPWrestle::StaticClass();
    {static FNativeFunctionLookup methods[]={
        MAP_NATIVE(UMMOUIPVPWrestle, execInitTotemGlowColor)
        {NULL,NULL}};
     GNativeLookupFuncs.Set(FName("MMOUIPVPWrestle"),methods);}
    UMMOUIRechargeMonthly::StaticClass();
    UMMOUIRecyclePanel::StaticClass();
    {static FNativeFunctionLookup methods[]={
        MAP_NATIVE(UMMOUIRecyclePanel, execNativeInitLoad)
        {NULL,NULL}};
     GNativeLookupFuncs.Set(FName("MMOUIRecyclePanel"),methods);}
    UMMOUIRecyclePreviewPanel::StaticClass();
    UMMOUIRecycleRecordPanel::StaticClass();
    UMMOUIRiftEntrance::StaticClass();
    UMMOUIRiftInfo::StaticClass();
    UMMOUIRiftSummary::StaticClass();
    UMMOUISabacApexMatchInfo::StaticClass();
    UMMOUISabacApexSeasonRank::StaticClass();
    UMMOUISabacNoticeViewPanel::StaticClass();
    UMMOUIShura3V3KnockoutMatch::StaticClass();
    UMMOUIShura3V3QualifyingMatch::StaticClass();
    UMMOUISoulStone::StaticClass();
    UMMOUISubmitItem::StaticClass();
    {static FNativeFunctionLookup methods[]={
        MAP_NATIVE(UMMOUISubmitItem, execSetLocalizationData)
        {NULL,NULL}};
     GNativeLookupFuncs.Set(FName("MMOUISubmitItem"),methods);}
    UMMOUISwornBrotherCreate::StaticClass();
    UMMOUISwornBrotherMain::StaticClass();
    UMMOUISwornBrotherRecruit::StaticClass();
    {static FNativeFunctionLookup methods[]={
        MAP_NATIVE(UMMOUISwornBrotherRecruit, execNativeInitLoad)
        {NULL,NULL}};
     GNativeLookupFuncs.Set(FName("MMOUISwornBrotherRecruit"),methods);}
    UMMOUISwornBrotherSearch::StaticClass();
    UMMOUISwornFlagPanel::StaticClass();
    {static FNativeFunctionLookup methods[]={
        MAP_NATIVE(UMMOUISwornFlagPanel, execNativeInitLoad)
        {NULL,NULL}};
     GNativeLookupFuncs.Set(FName("MMOUISwornFlagPanel"),methods);}
    UMMOUITowerPanel::StaticClass();
    UMMOUITransformRing::StaticClass();
    UMMOUIUnrealWing::StaticClass();
    UMMOUIUpgradeGreen::StaticClass();
    UMMOUIWantedList::StaticClass();
    UMMOUIWeaponBless::StaticClass();
    UMMOUIWeaponPropertyRplc::StaticClass();
    UMMOUIWeaponSkillInherit::StaticClass();
    UMMOUIWeaponSkillSwitch::StaticClass();
    UMMOUIWeaponUpgrade::StaticClass();
    UMMOUIWeddingBanquet::StaticClass();
    UMMOUIWeeklyPreferences::StaticClass();
    UMMOUIWepnUpgradeAgain::StaticClass();
    UMMOUIWepnUpgradeSummit::StaticClass();
    UPlayerActionEx_AutoMoveTo::StaticClass();
}
#undef DECLARE_CLASS
#undef DECLARE_CASTED_CLASS
#undef DECLARE_ABSTRACT_CLASS
#undef DECLARE_ABSTRACT_CASTED_CLASS

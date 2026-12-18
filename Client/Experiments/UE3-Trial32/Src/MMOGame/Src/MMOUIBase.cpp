#include "stdafx.h"
#include "MMOGameUIClasses.h"
#include "MMOFacade.h"
#include "FSMIO.h"
#include "MMOFreeTipsUIManager.h"
#include "MMOGuideManager.h"
#include "MMOHelperData.h"

IMPLEMENT_CLASS(UMMOUIBase)
IMPLEMENT_CLASS(UMMOUIBaseSlotContainer)
//extern bool g_lockMouseCursorForUI;

void UMMOUIBase::OnNativeGameEvent(struct MMOGameEvent* evt)
{

}

void UMMOUIBaseSlotContainer::ClearUI()
{
	
}


UBOOL UMMOUIBaseSlotContainer::OnLeftMousePress(class UGFxObject* mc,BYTE SlotType,BYTE ContainerID,INT SlotID,UBOOL bDefault) 
{ 
    return FALSE; 
} 

 UBOOL UMMOUIBaseSlotContainer::OnLeftMouseClick(class UGFxObject* mc,BYTE SlotType,BYTE ContainerID,INT SlotID,UBOOL bDefault)
{
	return FALSE;
}
//------------------------------------------------------------------------
UBOOL UMMOUIBaseSlotContainer::OnRightMouseClick(class UGFxObject* mc,BYTE SlotType,BYTE ContainerID,INT SlotID,UBOOL bDefault)
{
	return FALSE;
}
//------------------------------------------------------------------------

UBOOL UMMOUIBaseSlotContainer::OnDragDrop(class UGFxObject* SrcSlotMC,class UGFxObject* DestSlotMC, BYTE SrcSlotType,BYTE SrcContainerID,INT SrcSlotID,BYTE DestSlotType,BYTE DestContainerID,INT DestSlotID)
{
	return FALSE;
}

UBOOL UMMOUIBaseSlotContainer::OnDoubleClickSlot(class UGFxObject* SrcSlotMC,BYTE SrcSlotType,BYTE SrcContainerID,INT SrcSlotID,UBOOL bDefault)
{
	return FALSE;
}


void UMMOUIBaseSlotContainer::PreOnShow(UBOOL show)
{
	Super::PreOnShow(show);

	//if(show)
	//{
	//}
	//else
	//{
	//	if( MMOUI::GetUIManager()->GetCurrentItemSlotActionListener() == this )			
	//	{
	//		MMOUI::GetUIManager()->SetCurrentItemSlotActionListener(LastItemActionListener);
	//	}
	//}
}

void UMMOUIBaseSlotContainer::PostOnShow(UBOOL show)
{
	Super::PostOnShow(show);

//	if(show)
//	{
//		if(MMOUI::GetUIManager()->GetCurrentItemSlotActionListener() != this)
//		{
//			LastItemActionListener =  MMOUI::GetUIManager()->GetCurrentItemSlotActionListener();
//			MMOUI::GetUIManager()->SetCurrentItemSlotActionListener(this);	
//		}
//	}
//	else
//	{
//// 		if( MMOUI::GetUIManager()->GetCurrentItemSlotActionListener() == this )			
//// 			MMOUI::GetUIManager()->SetCurrentItemSlotActionListener(LastItemActionListener);
//	}
}

void UMMOUIBaseSlotContainer::OnFocusGained()
{
	UMMOUIBase::OnFocusGained();


	//UBOOL IsVisible = GetBool("visible");
	//if( IsVisible ){

	//	//add by JimZhang@sdna.com
	//	if(MMOUI::GetUIManager()->GetCurrentItemSlotActionListener() != this)
	//	{
	//		//MMOUI::MoveToTop(this);
	//		LastItemActionListener =  MMOUI::GetUIManager()->GetCurrentItemSlotActionListener();
	//		MMOUI::GetUIManager()->SetCurrentItemSlotActionListener(this);	
	//	}
	//	//LastItemActionListener =  MMOUI::GetUIManager()->GetCurrentItemSlotActionListener();
	//	//MMOUI::GetUIManager()->SetCurrentItemSlotActionListener(this);	
	//}

	//UMMOUIBase::OnFocusGained();
}

void UMMOUIBaseSlotContainer::OnFocusLost()
{
	UMMOUIBase::OnFocusLost();
	
	//if( MMOUI::GetUIManager()->GetCurrentItemSlotActionListener() == this ){
	//	MMOUI::GetUIManager()->SetCurrentItemSlotActionListener(LastItemActionListener);
	//}
}

 INT UMMOUIBaseSlotContainer::GetSlotType()
 {
// 	check(FALSE);
 	return (INT)E_CONSLOT_EQUIPPED;
 }
//------------------------------------------------------------------------
// UMMOUIBase
//------------------------------------------------------------------------
void UMMOUIBase::ClearUI()
{

}

void UMMOUIBase::ToogleVisible()
{
	ChangeVisible();
	if( !IsVisible)
		return;

	GotoAndStopI(0);
}

//------------------------------------------------------------------------
class UMMOUIBase* UMMOUIBase::FindUIPanel(FName inFriendlyName)
{
	return MMOUI::FindUIPanel(inFriendlyName);
}
//------------------------------------------------------------------------
class UItem* UMMOUIBase::FindItemTemplate(BYTE ContainerID,INT SlotID)
{
	return MMOFacade::getSingleton().FindItemTemplate(ContainerID, SlotID);
}
//------------------------------------------------------------------------
class UItem* UMMOUIBase::FindItemTemplateByID(INT ItemTemplateID)
{
	return MMOFacade::getSingleton().FindItemTemplate(ItemTemplateID);
}

void UMMOUIBase::Init()
{
	IsInitialized = TRUE;
	MMOFreeTipsUIManager::getSingleton().AddTipsListenerByName(this);
	if( GFXPlayer ){
		SWFName = GFXPlayer->GetPanelPriorityAndSWF(FriendlyName,CurrentDisplayPriority);
		//CurrentDisplayPriority = GFXPlayer->GetPanelPriority( FriendlyName );
	}
}

void UMMOUIBase::UnInit()
{
	IsInitialized = FALSE;

	MMOUI::RegisterUIPanel(NULL, FriendlyName);
	DeleteEventAdapter();
}

UBOOL UMMOUIBase::OnEsc()
{
	if(CloseOnEsc && IsVisible ){
		MMOUI::GetUIManager()->ShowPanelEx(FriendlyName,FALSE, "");
		return TRUE;
	}
	return FALSE;
}

void UMMOUIBase::PreOnShow(UBOOL v)
{
	if(v==FALSE && GetVisible())
	{
		MMOUI::RemoveTop(this);
		CanMoveTop = FALSE;
	}
}

void UMMOUIBase::PostOnShow(UBOOL v)
{
	if(v)
	{
		CanMoveTop = TRUE;
		MMOUI::MoveToTop(this);

		// determine whether the current panel should show the help button
		HelperData data;
		if (MMOHelperData::getSingleton().GetHelperData(FriendlyName.ToString(), data))
		{
			eventCallShowHelperButton(TRUE);
		}
		else
		{
			eventCallShowHelperButton(FALSE);
		}
	}
	else
	{
		OnFocusLost();
	}
}

//-----------------------------------------------------------------
void UMMOUIBase::MoveCenterToScreenCenter( INT offsetX, INT offsetY)
{
	FVector2D scrSz = MMOFacade::GetScreenSize();

	INT panelX = scrSz.X / 2 + offsetX;
	INT panelY = scrSz.Y / 2 + offsetY;

	SetPosition( panelX, panelY );
}


void UMMOUIBase::NativeShow(UBOOL show)
{
	Show(show);
}

void UMMOUIBase::Show( UBOOL V, INT panelPriority )
{
	PreOnShow(V);

	//IsVisible = V;

	SetVisible(V);

	if(panelPriority == -1)
	{
		panelPriority = this->GFXPlayer->GetPanelPriority(FriendlyName);
	}

	if(V){
		
		static INT CurPanelPriority = panelPriority;   
		static FName CurPanelName = FriendlyName; 

		if(CurPanelName!=FriendlyName)
		{
			INT CurPriority = this->GetInt("CurPriority");
			if(CurPriority-1!=panelPriority || CurPanelPriority==panelPriority)
			{
				this->SetInt("CurPriority",panelPriority+1);	
				eventShowPanel(V, panelPriority); // use the newly refactored interface
			}
			CurPanelName = FriendlyName;
		}
		CurPanelPriority = panelPriority;

	}


	//if(V)
	//{
	//	//delete the dynamic UI closed last time
	//	MMOUI::GetUIManager()->CloseLastPlayerByPanelName(FriendlyName);
	//}
	//else
	//{
	//	//set this UI as the UI pending deletion
	//	MMOUI::GetUIManager()->SetLastPlayerNameByPanelName(FriendlyName);
	//}


	//iterate and close other open windows
	//MMOUI::GetUIManager()->OnUIShow(self, v);
	MMOUI::GetUIManager()->OnUIShow(this, V);

	PostOnShow(V);
	//NativeOnShow(v);
	//OnShow(v);
}

void UMMOUIBase::DeleteEventAdapter()
{
	if(EventAdapter)
	{
		EventAdapter->Delete();
		EventAdapter = NULL;
	}
}

void UMMOUIBase::NativeInitOnce()
{

}

void UMMOUIBase::OnShutDown()
{
}
//-----------------------------------------------------------------------
// void UMMOUIBase::PlayerHPChange(INT NewHP, INT MaxHP)
// {
// }
//------------------------------------------------------------------------
// void UMMOUIBase::PlayerMPChange(INT NewMP, INT MaxMP)
// {
// }
//------------------------------------------------------------------------
void UMMOUIBase::BagSlotChange(INT BagId,INT SlotId)
{
}
//------------------------------------------------------------------------
void UMMOUIBase::PlayerLevelChange(INT lastLv,INT newLv)
{
}
//-----------------------------------------------------------------------
void UMMOUIBase::PlayerTitleChange( INT TitleID )
{
}
//------------------------------------------------------------------------
void UMMOUIBase::OtherPlayerTitleChange(class AMMOPlayer* Pl,INT TitleID )
{
}
//-----------------------------------------------------------------------
void UMMOUIBase::PlayerPkModeChange( INT PkMode )
{
}
//------------------------------------------------------------------------
void UMMOUIBase::PlayerPkValueChange( int PkValue )
{
}
//-----------------------------------------------------------------------
void UMMOUIBase::OtherPlayerPkModeChange(class AMMOPlayer* Pl, INT PkMode )
{
}
//------------------------------------------------------------------------
void UMMOUIBase::OtherPlayerPkValueChange(class AMMOPlayer* Pl, int PkValue )
{
}
//------------------------------------------------------------------------
void UMMOUIBase::PlayerAttributeChange( INT AtrrId, INT inValue )
{

}
//------------------------------------------------------------------------
void UMMOUIBase::PlayerExpChange( INT CurrentExp, INT MaxExp,INT ChangeExp )
{

}
//------------------------------------------------------------------------
void UMMOUIBase::PlayerMoneyChange( BYTE MoneyType, INT DeltaMoney )
{

}
//------------------------------------------------------------------------
void UMMOUIBase::NPCHpChange( class ANPC* NPC, INT HP)
{

}
//------------------------------------------------------------------------
void UMMOUIBase::TargetActorChange(BYTE Type,class AMMOActor* actor)
{}
//------------------------------------------------------------------------
void UMMOUIBase::OtherPlayerHpChange(class AMMOPlayer* pl,INT HP)
{

}
//------------------------------------------------------------------------
void UMMOUIBase::OtherPlayerMpChange(class AMMOPlayer* pl,INT MP)
{

}

void UMMOUIBase::ItemChange(INT ContainerID,INT SlotID)
{
}

void UMMOUIBase::SoldItemChange()
{
}


void UMMOUIBase::ItemDelete(INT ContainerID, INT SlotID)
{
	
}
///------------------------------------------------------------------------
//void UMMOUIBase::UpdateMyTeam()
//{
//
//}
///------------------------------------------------------------------------
void UMMOUIBase::UpdateTeamMate(INT UIPos , INT Pos )
{

}
///------------------------------------------------------------------------
void UMMOUIBase::UpdateMyFriend()
{

}

///------------------------------------------------------------------------

//
//void UMMOUIBase::SetFriendItemValue(INT GroupID,INT pos,const FString& PlayerName,INT Lv,const FString& Carrer,const FString& Location,const FString& Sign,INT RoleId,INT Status)
//{
//
//}
//------------------------------------------------------------------------
//void UMMOUIBase::NativeReceiveMessage(INT ChannelId,INT TargetId,const FString& MessageContent,const FString& SenderName )
//{
//
//}
//---------------------------------------------------------------------------------------------------------------
void UMMOUIBase::PlayerLevelUp(INT NewLv)
{

}
//---------------------------------------------------------------------------------------------------------------
//void UMMOUIBase::AddedAttentionBy(INT RoleId,const FString& RoleName)
//{
//
//}
//---------------------------------------------------------------------------------------------------------------
void UMMOUIBase::FriendChatMsg(INT RoleId,const FString& Content)
{

}

//---------------------------------------------------------------------------------------------------------------
void UMMOUIBase::UnReadFriendChatMsgChange()
{

}
//---------------------------------------------------------------------------------------------------------------
void UMMOUIBase::AddNewNpcData(class ANPC* npc)
{

}

//---------------------------------------------------------------------------------------------------------------
void UMMOUIBase::UpdatePlayerReputation(class AMMOPlayer* Pl,INT ForceID,INT newReputation, INT lastReputation)
{

}

//---------------------------------------------------------------------------------------------------------------
void UMMOUIBase::PlayerBaseInfoChange()
{

}
//---------------------------------------------------------------------------------------------------------------
void UMMOUIBase::SkillSlotChange()
{

}
//---------------------------------------------------------------------------------------------------------------
void UMMOUIBase::UpdateTeamContent()
{

}

//---------------------------------------------------------------------------------------------------------------
//void UMMOUIBase::UpdateAllTeamMate()
//{
//
//}
////---------------------------------------------------------------------------------------------------------------
//void UMMOUIBase::UpdateTeamMateNum( int MateNum )
//{
//
//}

//---------------------------------------------------------------------------------------------------------------
void UMMOUIBase::EnterScene()
{
	Show(DefaultVisible);
}
//---------------------------------------------------------------------------------------------------------------
void UMMOUIBase::ChangeScene()
{

}
//---------------------------------------------------------------------------------------------------------------
void UMMOUIBase::EnterLogin()
{
	Show(false);
}

void UMMOUIBase::TickForTestInteractNPCDistance(float deltaTime)
{
	if(IsTargetOutDistanceClose&&(this->IsVisible))
	{
		//portable shop can directly open certain UIs
		if (IsShowWithOutTarget)
		{
			return;
		}

		AMMOActor* selectActor = Cast<AMMOActor>(MMOFacade::getSingleton().GetMainController()->GetSelectTarget());
		if(!selectActor)
		{
			Show(FALSE);
		}
		else
		{
			static INT fTimeSpan = 0;
			if(++fTimeSpan > 10)
			{
				fTimeSpan = 0;//delay the distance check once
				INT CurDistance = (selectActor->Location-MMOFacade::getSingleton().GetMainController()->Pawn->Location).Size2D();
				if(CurDistance >= nTargetMaxDistance)
					Show(FALSE);
			}
		}
	}//end of if IsVisible
}

//------------------------------------------------------------------------

void UMMOUIBase::OnStallStateChange(BYTE state)
{

}


 void UMMOUIBase::OnFocusGained()
 {	 
	 //TArray<struct FASValue> Args;
	 //Invoke(TEXT("OnFocusGained"),Args);
	 //MMOUI::OnFocusGained(this);
 }

 void UMMOUIBase::OnFocusLost()
 {
// 	  MMOUI::OnFocusLost(this);
// 	 TArray<struct FASValue> Args;
// 	 Invoke(TEXT("OnFocusLost"),Args);
 }
 
UBOOL UMMOUIBase::CanFocusGained()
{
	TArray<struct FASValue> Args;
	FASValue ret = Invoke(TEXT("CanFocusGained"),Args);

	if (ret.Type == AS_Boolean)
	{
		return ret.B ;
	}
	else
	{
		return TRUE;
	}
}

UBOOL UMMOUIBase::CanFocusLost()
{
	TArray<struct FASValue> Args;
	FASValue ret = Invoke(TEXT("CanFocusLost"),Args);

	if (ret.Type == AS_Boolean)
	{
		return ret.B;
	}
	else
	{
		return true;
	}
}
 
UBOOL UMMOUIBase::SkipCaptureInputKey(const FString& key,BYTE eIE,const FString& strHoverControllerName,FVector2D ClickPosInMovieSpace)
{
	return FALSE;
}

 
void UMMOUIBase::NativeInitLoad()
{	
	Show(FALSE);
}

void UMMOUIBase::UnitWidget()
{
	Show(DefaultVisible);
}

void UMMOUIBase::ChangeVisible()
{
	IsVisible = GetBool(TEXT("visible"));
	Show(!IsVisible, CurrentDisplayPriority);
}

UBOOL UMMOUIBase::GetVisible()
{
    IsVisible = GetBool(TEXT("visible"));
    return IsVisible;
}

void UMMOUIBase::SetVisible(UBOOL bValue)
{
	IsVisible = bValue;
	SetBool(TEXT("visible"),bValue);
}


void UMMOUIBase::SetItemSlotCD( UGFxObject* itemSlot , INT curCD , INT maxCD )
{
	if(!itemSlot)
	{
		return;
	}

	FASValue asLeftMiniSec(EC_EventParm);
	asLeftMiniSec.Type = AS_Int;
	asLeftMiniSec.I = curCD;

	FASValue asTotalMiniSec(EC_EventParm);
	asTotalMiniSec.Type = AS_Int;
	asTotalMiniSec.I = maxCD;

	TArray<struct FASValue> asArguments;
	asArguments.AddItem(asLeftMiniSec);
	asArguments.AddItem(asTotalMiniSec);

	itemSlot->Invoke( TEXT("SetCD") , asArguments );
}

void UMMOUIBase::StopItemSlotCD( UGFxObject* itemSlot )
{
	if(itemSlot)
	{
		TArray<struct FASValue> asArguments;
		itemSlot->Invoke( TEXT("CancelCD") , asArguments );
	}
}

void UMMOUIBase::SetShowWithOutTarget(UBOOL bValue)
{
	IsShowWithOutTarget = bValue;
}

void UMMOUIBase::SetItemSlotData(class UGFxObject* mc,class UItem* tItem,BYTE SlotType,BYTE ContainerID,INT SlotID, BYTE  inISS )
{
	GFXPlayer->SetItemSlotData( mc, tItem, SlotType, ContainerID, SlotID,inISS);
}
// Only convert fields present in the cooked package. Do not cast an opaque script array to a native row type.
namespace CookedUi {
static void Row(UMMOUIBase* ui,UGFxObject* out,UStruct* def,BYTE* mem,INT depth);
static UGFxObject* List(UMMOUIBase* ui,UArrayProperty* prop,BYTE* mem,INT depth)
{
    UGFxObject* arr=ui->GFXPlayer->CreateArray();
    if(!arr||!prop||!prop->Inner||!mem||depth>4)return arr;
    FScriptArray* v=(FScriptArray*)mem;
    UProperty* inner=prop->Inner;
    if(!v->GetData()||v->Num()<0||v->Num()>4096||inner->ElementSize<=0)return arr;
    for(INT i=0;i<v->Num();++i){
        BYTE* el=(BYTE*)v->GetData()+inner->ElementSize*i;
        if(UStructProperty* row=Cast<UStructProperty>(inner)){
            UGFxObject* o=ui->GFXPlayer->CreateObject(TEXT("Object"));
            if(o){Row(ui,o,row->Struct,el,depth+1);arr->SetElementObject(i,o);}
        }else if(Cast<UStrProperty>(inner))arr->SetElementString(i,*(FString*)el);
        else if(Cast<UIntProperty>(inner))arr->SetElementInt(i,*(INT*)el);
    }
    return arr;
}
static void Row(UMMOUIBase* ui,UGFxObject* out,UStruct* def,BYTE* mem,INT depth)
{
    if(!def||!out||depth>4)return;
    for(TFieldIterator<UProperty> it(def);it;++it){
        UProperty* p=*it;
        FString name=p->GetName();
        if(!depth && name.Left(3)!=TEXT("UI_"))continue;
        BYTE* field=mem+p->Offset;
        FString key=depth?name:(name.Mid(3)).ToLower();
        if(UStrProperty* str=Cast<UStrProperty>(p)){
            out->SetString(*name,*(FString*)field);
            out->SetString(*key,*(FString*)field);
            if(!depth && key.InStr(TEXT("_"))>=0)out->SetString(*key.Mid(key.InStr(TEXT("_"))+1),*(FString*)field);
        }else if(UArrayProperty* array=Cast<UArrayProperty>(p)){
            UGFxObject* data=List(ui,array,field,depth);
            if(data){out->SetObject(*name,data);out->SetObject(*key,data);}
        }else if(Cast<UIntProperty>(p))out->SetInt(*key,*(INT*)field);
        else if(UBoolProperty* b=Cast<UBoolProperty>(p))out->SetBool(*key,(*(BITFIELD*)field & b->BitMask)!=0);
    }
}
static UGFxObject* Choices(UMMOUIBase* ui,const TCHAR* key)
{
    UArrayProperty* p=FindField<UArrayProperty>(ui->GetClass(),key);
    return List(ui,p,p?(BYTE*)ui+p->Offset:NULL,0);
}
static void Deliver(UMMOUIBase* ui,const TCHAR* eventName,UGFxObject* data,UGFxObject* second=NULL)
{
    UFunction* f=ui->FindFunction(FName(eventName));
    UGFxObject* argv[2]={data,second};
    if(f&&data&&f->ParmsSize==sizeof(UGFxObject*)*(second?2:1))ui->ProcessEvent(f,argv);
}
}
void PopulateCookedPanel(UMMOUIBase* ui,const TCHAR* operation)
{
    using namespace CookedUi;
    if(!ui||!ui->GFXPlayer)return;
    FString op=operation;
    if(op==TEXT("NativeInitLoad")){
        ui->UMMOUIBase::NativeInitLoad();
        if(UFunction* init=ui->FindFunction(FName(TEXT("InitWidget"))))
            if(init->ParmsSize==0)ui->ProcessEvent(init,NULL);
        return;
    }
    if(op==TEXT("SetGuildForeignInfoData")){
        UGFxObject* ally=Choices(ui,TEXT("_FriendlyGuildForeignCost"));
        UGFxObject* enemy=Choices(ui,TEXT("_HostileGuildForeignCost"));
        Deliver(ui,TEXT("CallAsSetGuildForeignInfoData"),ally,enemy);
        return;
    }
    if(op==TEXT("SetOccupationFilter") && ui->IsA(UMMOUIRankListPanel::StaticClass())){
        Deliver(ui,TEXT("CallSetFilterBtnLabel"),Choices(ui,TEXT("FilterBtnLabelArr")));return;
    }
    UGFxObject* data=ui->GFXPlayer->CreateObject(TEXT("Object"));
    if(!data)return;
    if(op==TEXT("SetLocalizationData")){
        Row(ui,data,ui->GetClass(),(BYTE*)ui,0);
        Deliver(ui,TEXT("CallAsSetLocalizationData"),data);
    }else if(op==TEXT("SetPkOptionPanelData")){
        UMMOUIMyInfo* info=Cast<UMMOUIMyInfo>(ui);
        if(info)data->SetInt(TEXT("currentPkMode"),info->CurrentPkMode);
        Deliver(ui,TEXT("CallAsSetPkOptionPanelData"),data);
    }else if(op==TEXT("SetOccupationFilter") || op==TEXT("InitTotemGlowColor")){
        UGFxObject* jobs=ui->GFXPlayer->CreateArray();
        if(!jobs)return;
        for(INT i=0;i<7;++i){
            UGFxObject* choice=ui->GFXPlayer->CreateObject(TEXT("Object"));
            if(!choice) return;
            FString key=FString::Printf(TEXT("MMOGame.Login.CareerDesc%d"),i);
            choice->SetInt(TEXT("classId"),i);
            choice->SetString(TEXT("description"),MMOUI::ParseLocalizedPropertyPath(*key));
            jobs->SetElementObject(i,choice);
        }
        Deliver(ui,op==TEXT("SetOccupationFilter")?TEXT("CallSetOccupationFilter"):TEXT("CallASInitTotemGlowColor"),jobs);
    }
}

#include "stdafx.h"
#include "message_handler.h"
#include "role.h"
#include "item_bag.h"
#include "equipment_extra.h"
#include "ws_appearance_runtime.h"
#include "imessage_notifier.h"
#include <cstring>
namespace {
unsigned TalentRead(const unsigned char* p,unsigned n){unsigned v=0;for(unsigned i=0;i<n;++i)v|=unsigned(p[i])<<(8*i);return v;}
}
BOOL CCliMessageHandler::DoTalentData(CRole* role,BOOL full,INT32 slot){
 if(!role)return FALSE;auto frame=full?role->GetWsTalent().State().Snapshot(role->GetObjID()):role->GetWsTalent().State().Acknowledge(slot);
 if(frame.empty())return FALSE;
 auto send=[&](const std::vector<std::uint8_t>& wire){auto size=UINT32(wire.size()+4);auto* p=reinterpret_cast<unsigned char*>(m_poPacketAllocator->Alloc(size));if(!p)return FALSE;p[0]=254;p[1]=1;p[2]=static_cast<unsigned char>(size);p[3]=static_cast<unsigned char>(size>>8);memcpy(p+4,wire.data(),wire.size());return m_poNotifier->SendToUser(role->GetSessionID(),reinterpret_cast<PACKET_BUFFER*>(p),size);};
 BOOL ok=send(frame);if(!DoTalentAttributes(role))ok=FALSE;return ok;
}
BOOL CCliMessageHandler::DoTalentAttributes(CRole* role){
 if(!role)return FALSE;BOOL ok=TRUE;const auto nativeValues=role->GetWsTalent().DisplayAttributes(role);
 std::array<int,23> values{};std::copy(nativeValues.begin(),nativeValues.end(),values.begin());
 const int extraIDs[9]{100,69,70,77,78,79,80,81,82};for(int i=0;i<9;++i)values[8+i]=cqyh::equipment_extra::DisplayValue(role,extraIDs[i]);
 // 87/88 already include the class-appropriate wing via Extended().
 // Client group 5, row 5 uses catMF (66). Convert whole percent points from extra 90 to UI basis points only.
 values[22]=int((std::min)(INT64(INT32_MAX),INT64(cqyh::equipment_extra::Value(role,90))*100));
 const int ids[23]={68,85,86,87,88,106,107,108,100,69,70,77,78,79,80,81,82,67,83,84,101,102,66};
 for(int i=0;i<23;++i){
  const int wire=ids[i];
  if(wire!=87&&wire!=88){
   const auto add=cqyh::appearance::PanelBonus(role,wire);
   if(wire>=77&&wire<=80)values[i]+=int(INT64(RATE_MAX-values[i])*add/RATE_MAX);
   else values[i]+=add;
  }
  constexpr unsigned size=11;auto* p=reinterpret_cast<unsigned char*>(m_poPacketAllocator->Alloc(size));if(!p){ok=FALSE;continue;}
  p[0]=254;p[1]=1;p[2]=size;p[3]=0;p[4]=77;p[5]=0;p[6]=static_cast<unsigned char>(ids[i]);
  const auto value=static_cast<std::uint32_t>(values[i]);for(int j=0;j<4;++j)p[7+j]=static_cast<unsigned char>(value>>(8*j));
  if(!m_poNotifier->SendToUser(role->GetSessionID(),reinterpret_cast<PACKET_BUFFER*>(p),size))ok=FALSE;
 }return ok;
}
void CCliMessageHandler::OnWsTalent(CRole* role,const char* data){
 if(!role||!data)return;auto* p=reinterpret_cast<const unsigned char*>(data);auto size=TalentRead(p+2,2);if(size<6)return;auto message=TalentRead(p+4,2);
 if(message==209||message==102){
    int ret=errItemCannotUse;
    if(message==209&&size==10)ret=role->GetItemBag()->WsTownService(209,p[6],p[7],p[8]);
    if(message==209&&ret==errSuccess)DoWsAppearance(role,309,nullptr,0,FALSE);
    if(message==102&&size==16)ret=role->GetItemBag()->WsTownService(102,p[7],int(TalentRead(p+8,4)),int(TalentRead(p+12,4)));
    if(ret!=errSuccess)DoErrorCodeNotify(role,ret,0,0);
    return;
 }
 if(message<257||message>259||size!=(message==258?10u:14u))return;auto slot=TalentRead(p+6,4);if(slot>6)return;auto parameter=message==258?0u:TalentRead(p+10,4);if(message==259&&parameter>2)return;
 auto result=role->GetWsTalent().Handle(role,int(message),int(slot),int(parameter));
 if(result!=cqyh::talent::Result::Ok){
  int error=errItemInvalidPos;using R=cqyh::talent::Result;
  if(result==R::NeedMaterial)error=errItemNotEnough;
  else if(result==R::NeedExperience)error=errItemNotEnoughExp;
  else if(result==R::RoleLevel)error=errRoleLowLevel;
  else if(result==R::Locked||result==R::SealLevel)error=errSpellSlotLocked;
  else if(result==R::Full)error=role->GetWsTalent().State().Get(slot).level==30?errPracticeAlreadyMax:errItemFull;
  DoErrorCodeNotify(role,error,0,0);DoTalentData(role,FALSE,int(slot));return;
 }
 DoTalentData(role,FALSE,int(slot));DoSyncRolePow(role,role);
 // Request the normal role save; the authoritative progression and consumed
 // inventory travel in the same existing role blob, rather than a side SQL write.
 if(message!=257)DoSaveRole(role,FALSE); // Injection follows the existing autosave/logout snapshot; avoid a DB write per roll.
}

#include "stdafx.h"
#include "message_handler.h"
#include "role.h"
#include "imessage_notifier.h"
#include <cstring>
namespace {
unsigned TalentRead(const unsigned char* p,unsigned n){unsigned v=0;for(unsigned i=0;i<n;++i)v|=unsigned(p[i])<<(8*i);return v;}
}
BOOL CCliMessageHandler::DoTalentData(CRole* role,BOOL full,INT32 slot){
 if(!role)return FALSE;auto frame=full?role->GetWsTalent().State().Snapshot(role->GetObjID()):role->GetWsTalent().State().Acknowledge(slot);
 if(frame.empty())return FALSE;
 auto send=[&](const std::vector<std::uint8_t>& wire){auto size=UINT32(wire.size()+4);auto* p=reinterpret_cast<unsigned char*>(m_poPacketAllocator->Alloc(size));if(!p)return FALSE;p[0]=254;p[1]=1;p[2]=static_cast<unsigned char>(size);p[3]=static_cast<unsigned char>(size>>8);memcpy(p+4,wire.data(),wire.size());return m_poNotifier->SendToUser(role->GetSessionID(),reinterpret_cast<PACKET_BUFFER*>(p),size);};
 BOOL ok=send(frame);auto extended=role->GetWsTalent().Extended(role);const int ids[5]={68,85,86,87,88};
 for(int i=0;i<5;++i){std::vector<std::uint8_t> attr{77,0,static_cast<std::uint8_t>(ids[i]),0,0,0,0};auto value=static_cast<std::uint32_t>(extended.values[i+1]);for(int j=0;j<4;++j)attr[3+j]=static_cast<std::uint8_t>(value>>(8*j));if(!send(attr))ok=FALSE;}return ok;
}
void CCliMessageHandler::OnWsTalent(CRole* role,const char* data){
 if(!role||!data)return;auto* p=reinterpret_cast<const unsigned char*>(data);auto size=TalentRead(p+2,2);if(size<6)return;auto message=TalentRead(p+4,2);
 if(message<257||message>259||size!=(message==258?10u:14u))return;auto slot=TalentRead(p+6,4);if(slot>5)return;auto parameter=message==258?0u:TalentRead(p+10,4);if(message==259&&parameter>2)return;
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

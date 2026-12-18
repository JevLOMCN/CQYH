#include "stdafx.h"
#include "message_handler.h"
#include "role.h"
#include "ws_dragon_runtime.h"
#include "ws_awakening.h"
#include "imessage_notifier.h"
#include <cstring>
BOOL CCliMessageHandler::DoWsDragon(CRole* role,const unsigned char* wire,UINT32 length){
 if(!role||!wire||length<2||length>65527)return FALSE;const unsigned size=length+4;auto* p=reinterpret_cast<unsigned char*>(m_poPacketAllocator->Alloc(size));if(!p)return FALSE;
 p[0]=253;p[1]=1;p[2]=static_cast<unsigned char>(size);p[3]=static_cast<unsigned char>(size>>8);std::memcpy(p+4,wire,length);
 return m_poNotifier->SendToUser(role->GetSessionID(),reinterpret_cast<PACKET_BUFFER*>(p),size);
}
void CCliMessageHandler::OnWsDragon(CRole* role,const char* data){
 if(!role||!data)return;const auto* p=reinterpret_cast<const unsigned char*>(data);const unsigned size=cqyh::dragon::Read(p+2,2);if(size<6||size>23)return;
 if(p[5]==0&&(p[4]==228||p[4]==229)){cqyh::awakening::Handle(role,p+4,size-4);return;}
 const int result=cqyh::dragon::Handle(role,p+4,size-4);if(result!=errSuccess)DoErrorCodeNotify(role,result,0,0);
}

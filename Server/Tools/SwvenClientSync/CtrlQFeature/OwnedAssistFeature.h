#pragma once
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <span>
#include "OwnedCanonicalRoles.h"
namespace owned_assist_feature {
inline bool Eligible(unsigned op,size_t size,unsigned mode,bool sameThread){return sameThread&&op==12&&size==176&&mode==2;}
// Called only after signed Begin176, selected identity/epoch and exact Shipping
// scene validation. Byte139 is the documented backend auto-battle availability.
inline bool ApplyVerifiedBegin(unsigned char* image,unsigned op,std::span<const unsigned char> body,DWORD thread,FILE* log){
 if(!Eligible(op,body.size(),body.size()>139?body[139]:0,thread==GetCurrentThreadId()))return false;
 const unsigned char signature[]={0xf6,0xc2,0x01,0x41,0xb8,0,0,0,0,0xb8,0,0,0,0,0x41,0x0f,0x97,0xc0,0xf6,0xc2,0x04,0x0f,0x97,0xc0};
 if(!owned_canonical_roles::Memory(image+0x10ec1a0,sizeof(signature))||std::memcmp(image+0x10ec1a0,signature,sizeof(signature))||!owned_canonical_roles::Memory(image+0x3089c00+0x748,12,true))return false;
 unsigned before=0,after=0;std::memcpy(&before,image+0x3089c00+0x748,4);
 reinterpret_cast<void(__fastcall*)(void*,unsigned char)>(image+0x10ec1a0)(image+0x3089c00,body[139]);
 std::memcpy(&after,image+0x3089c00+0x748,4);
 if(log){fprintf(log,"Canonical auto-battle feature from actual Begin139=%u: available=%u->%u; native setter, server entitlement still required\n",unsigned(body[139]),before,after);fflush(log);}return after==1;
}
}
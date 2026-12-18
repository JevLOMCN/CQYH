#pragma once
#include "OwnedSceneBridge.h"
#include "DropSnapshot.h"
namespace owned_drop_bridge {
using Bytes=std::span<const unsigned char>;
inline bool Signature(unsigned char* image,size_t rva,std::initializer_list<unsigned char> bytes){return owned_canonical_roles::Memory(image+rva,bytes.size())&&!memcmp(image+rva,bytes.begin(),bytes.size());}
inline bool NativeIdentity(unsigned char* image){
 return owned_role_bridge::ModuleIdentity(image,"084cece9319d45d5dcd9702c79d7c78dc922c0ade300c965ed1b32b5d058d26e","c0c1e4921f7f7a2e5bfcc83c10d2749717bdc6126433cd9ef3061a2dd98b84c5")&&
 Signature(image,0xcd5ff0,{0x40,0x55,0x48,0x8d,0x6c,0x24,0xa9,0x48,0x81,0xec,0x90,0,0,0,0x48,0xc7,0x45,0x17,0xfe,0xff,0xff,0xff})&&
 Signature(image,0xcd6155,{0x8b,0x43,0x10,0x89,0x44,0x24,0x30,0x8b,0x43,0x1e,0x89,0x44,0x24,0x28,0x8b,0x43,0x1a});
}
// CD61E0's exact native call is CD5FF0(packet in RCX, length in EDX).
// No handler/vtable/code write. SEH is isolated from all vector destructors.
inline bool Invoke(unsigned char* image,const unsigned char* data,int size){
 __try{reinterpret_cast<void(__fastcall*)(const unsigned char*,int)>(image+0xcd5ff0)(data,size);return true;}
 __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
inline bool Handle(unsigned char* image,void* self,Bytes clear,FILE* log){
 if(clear.size()<8||memcmp(clear.data(),"OWNDROP1",8))return false;
 const auto& s=owned_scene_bridge::session;bool ok=clear.size()>=54&&clear.size()<=59787;
 std::uint64_t epoch{};if(ok)std::memcpy(&epoch,clear.data()+16,8);
 ok=ok&&image&&image==reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr))&&self==image+0x315dcd0&&owned_scene_bridge::Enabled()&&
    s.role&&s.epoch&&s.thread&&s.provider&&s.adapter&&GetCurrentThreadId()==s.thread&&
    owned_drop_packet::U16(clear,8)==150&&owned_drop_packet::U16(clear,10)==clear.size()-24&&
    owned_drop_packet::U32(clear,12)==s.role&&epoch==s.epoch;
 std::vector<unsigned char> native;
 if(ok){
  auto* c=owned_scene_provider::Read<void*>(image,0x3089c00+0x81c);auto* pawn=owned_scene_provider::Read<void*>(c,584);
  const auto state=owned_scene_provider::Read<unsigned>(image,0x326c980);
  ok=(state==3||state==4)&&owned_canonical_roles::Memory(pawn,2732)&&owned_scene_provider::Read<unsigned>(pawn,2728)==s.role&&
     NativeIdentity(image)&&owned_drop_packet::Native(clear.subspan(24),native);
 }
 if(ok)ok=Invoke(image,native.data(),static_cast<int>(native.size()));
 static ULONGLONG lastLog=0;const auto now=GetTickCount64();
 if(log&&(!lastLog||now-lastLog>=1000)){
  lastLog=now;
  if(ok)fprintf(log,"Owned drop applied via verified post-decode native body: role=%u epoch=%llu drop=%08x template=%u count=%u bytes=%zu\n",s.role,static_cast<unsigned long long>(s.epoch),owned_drop_packet::U32(native,16),owned_drop_packet::U32(native,26),owned_drop_packet::U32(native,30),native.size());
  else fprintf(log,"Owned drop rejected: packet/role/epoch/thread/module/native-call boundary; subsequent frames retained\n");
  fflush(log);
 }
 return true;
}
}

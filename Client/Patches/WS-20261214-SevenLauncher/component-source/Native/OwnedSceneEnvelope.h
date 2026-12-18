#pragma once
#include "OwnedSceneBegin.h"

namespace owned_scene_envelope {
struct View {
 std::uint16_t opcode=0;
 std::uint32_t selectedRole=0;
 std::uint64_t selectionEpoch=0;
 owned_canonical_roles::Bytes body{};
};
// Call only AFTER actual per-launch RSA verification. Both the selected role
// and epoch must agree with the same connection's accepted selection state.
inline bool Parse(owned_canonical_roles::Bytes clear,std::uint32_t role,
                  std::uint64_t epoch,View& out,std::string* why=nullptr){
 using owned_canonical_roles::U16;using owned_canonical_roles::U32;
 const auto fail=[&](const char* error){if(why)*why=error;return false;};
 if(!role||!epoch||clear.size()<26||std::memcmp(clear.data(),"OWNSCNE1",8))return fail("scene envelope identity/magic/minimum size");
 View v;v.opcode=U16(clear,8);v.selectedRole=U32(clear,12);
 v.selectionEpoch=owned_scene_begin::U64(clear,16);
 if(v.selectedRole!=role||v.selectionEpoch!=epoch||clear.size()!=24+size_t(U16(clear,10)))return fail("scene envelope role/epoch/length");
 v.body=clear.subspan(24);if(U16(v.body,0)!=v.opcode)return fail("scene envelope opcode mismatch");
 if(v.opcode==12){
  owned_scene_begin::Begin b;std::string error;
  if(!owned_scene_begin::Parse(v.body,b,error)){if(why)*why="begin body: "+error;return false;}
  if(b.role!=role)return fail("begin body role differs from selected role");
 }else if(v.opcode==14){
  if(v.body.size()!=1413||U16(v.body,2)!=1413||v.body[4]||v.body[5])return fail("attribute14 shape/header");
  for(unsigned id=0;id<=200;++id)
   if(v.body[6+id*7]!=id||v.body[11+id*7]||v.body[12+id*7])return fail("attribute14 identity/reserved");
 }else if(v.opcode==15){
  if(v.body.size()!=11)return fail("container source boundary");
 }else if(v.opcode==39){
  if(v.body.size()!=17||!U32(v.body,2)||!U32(v.body,6))return fail("enter scene body");
 }else if(v.opcode==41){
  if(v.body.size()!=23||!U32(v.body,6)||!U32(v.body,10)||v.body[22]>1)return fail("change scene body");
 }else return fail("scene envelope unsupported opcode");
 out=v;if(why)why->clear();return true;
}
}

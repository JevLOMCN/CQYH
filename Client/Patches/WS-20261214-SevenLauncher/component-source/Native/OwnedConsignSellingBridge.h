#pragma once
// Include after OwnedSceneBridge.h. Only the parent's verified signed12
// plaintext dispatch may call Handle; this is not an untrusted network entry.
#include "OwnedSceneBridge.h"
#include <array>
#include <span>
#include <set>
#include <cstddef>

namespace owned_consign_selling {
using Bytes=std::span<const unsigned char>;
inline unsigned U16(Bytes b,size_t at){return unsigned(b[at])|(unsigned(b[at+1])<<8);}
inline std::uint32_t U32(Bytes b,size_t at){std::uint32_t v{};std::memcpy(&v,b.data()+at,4);return v;}
inline std::uint64_t U64(Bytes b,size_t at){std::uint64_t v{};std::memcpy(&v,b.data()+at,8);return v;}
inline bool Item19(Bytes b,size_t& used){
 used=0;if(b.size()<38||b[0]!=19||!U64(b,1)||!U32(b,9)||b[13]>=9||U32(b,26)!=0)return false;
 const auto flags=U32(b,30),extra=U32(b,34);if((extra&~1u)||(flags&~0x49f81fu)||(U16(b,24)&255)>=8)return false;
 size_t at=38;auto take=[&](size_t n){if(n>b.size()-at)return false;at+=n;return true;};
 if((flags&1)&&!take(1))return false;
 for(unsigned i=0;i<4;i++)if((flags&(2u<<i))&&!take(2))return false;
 if((extra&1u)&&!take(2))return false;
 const auto groups=U16(b,24)>>8;
 for(unsigned g=0;g<8;g++)if(groups&(1u<<g)){
  const auto start=at;if(!take(6))return false;const auto mask=U16(b,start);if(mask&~63u)return false;
  for(unsigned i=0;i<6;i++)if((mask&(1u<<i))&&!take(2))return false;
 }
 if((flags&0x800)&&!take(1))return false;if((flags&0x1000)&&!take(11))return false;
 if((flags&0x2000)&&!take(4))return false;
 for(unsigned i=0;i<3;i++)if((flags&(0x4000u<<i))&&!take(4))return false;
 if((flags&0x80000)&&!take(4))return false;
 if((flags&0x400000)&&(!take(3)||b[at-3]>60))return false;
 used=at;return true;
}
struct View {std::uint32_t role{};std::uint64_t epoch{};Bytes body{};unsigned rows{};};
inline bool Parse(Bytes clear,std::uint32_t expectedRole,std::uint64_t expectedEpoch,View& out){
 out={};if(clear.size()<31||std::memcmp(clear.data(),"OWNCONS2",8)||U16(clear,8)!=674||
  U16(clear,10)!=clear.size()-24||!expectedRole||!expectedEpoch||U32(clear,12)!=expectedRole||U64(clear,16)!=expectedEpoch)return false;
 auto body=clear.subspan(24);if(U16(body,0)!=674||U16(body,2)!=body.size()||body[4]!=0||U16(body,5)>255)return false;
 size_t at=7;std::set<std::uint64_t> orders,guids;
 for(unsigned i=0;i<U16(body,5);i++){
  if(at>body.size()||body.size()-at<24)return false;
  const auto row=body.subspan(at,24);auto order=U64(row,0);
  if(!order||order>0xffffffffu||!orders.insert(order).second||U32(row,8)!=expectedRole||!U32(row,12)||U32(row,16)<U32(row,12)||!U32(row,20)||U32(row,20)>2000000000u)return false;
  at+=24;size_t used=0;if(!Item19(body.subspan(at),used)||!guids.insert(U64(body,at+1)).second)return false;at+=used;
 }
 if(at!=body.size())return false;out={expectedRole,expectedEpoch,body,U16(body,5)};return true;
}
inline bool Signature(unsigned char* image,size_t rva,std::initializer_list<unsigned char> wanted){
 return owned_canonical_roles::Memory(image+rva,wanted.size())&&!std::memcmp(image+rva,wanted.begin(),wanted.size());
}
inline unsigned NativeSignatureMask(unsigned char* image){
 unsigned mask=0;
 if(Signature(image,0xcd4a70,{0x48,0x85,0xd2,0x74,0x56,0x53,0x48,0x83,0xec,0x30,0x48,0xc7,0x44,0x24,0x20,0xfe}))mask|=1;
 if(Signature(image,0xe2f240,{0x48,0x8b,0xc4,0x55,0x57,0x41,0x54,0x48,0x8d,0x68,0xa1,0x48,0x81,0xec,0xa0,0x00}))mask|=2;
 if(Signature(image,0xb9b390,{0x8b,0x41,0x0c,0xc3}))mask|=4;
 // REX40 is part of this actual entry's byte signature even though the
 // disassembler prints the following 'push rbp' without displaying it.
 if(Signature(image,0xb40920,{0x40,0x55,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57}))mask|=8;
 if(Signature(image,0xb41130,{0x48,0x8b,0xc4,0x44,0x89,0x48,0x20,0x4c,0x89,0x40,0x18}))mask|=16;
 if(Signature(image,0xe26af0,{0x48,0x89,0x5c,0x24,0x10,0x57,0x48,0x83,0xec,0x20}))mask|=32;
 if(owned_scene_provider::Read<void*>(image,0x1e70880+0x448)==image+0xe2f240)mask|=64;
 if(owned_scene_provider::Read<void*>(image,0x1df47e0)==image+0xb9b390)mask|=128;
 if(owned_scene_provider::Read<void*>(image,0x315dcd0+0x400+675*8)==image+0xcd4a70)mask|=256;
 return mask;
}
inline bool NativeSignatures(unsigned char* image,FILE* log=nullptr){
 const auto mask=NativeSignatureMask(image);
 const bool code674=Signature(image,0xcd4a00,{0x48,0x83,0xec,0x28,0x48,0x85,0xd2,0x74,0x62,0x0f,0xb6,0x42,0x04,0x48,0x89,0x5c});
 const bool dispatch674=owned_scene_provider::Read<void*>(image,0x315dcd0+0x400+674*8)==image+0xcd4a00;
 if((mask!=511||!code674||!dispatch674)&&log){
  auto offset=[&](size_t at){const auto p=reinterpret_cast<uintptr_t>(owned_scene_provider::Read<void*>(image,at));const auto base=reinterpret_cast<uintptr_t>(image);return p>=base&&p-base<0x3500000?p-base:uintptr_t(-1);};
  fprintf(log,"Owned consign native attestation mask=%03x expected=1ff code675=%d ui=%d getId=%d parser=%d gfx=%d sellingEvent=%d uiVtable=%d eventVtable=%d dispatch675=%d ptrRva=%llx/%llx/%llx\n",mask,!!(mask&1),!!(mask&2),!!(mask&4),!!(mask&8),!!(mask&16),!!(mask&32),!!(mask&64),!!(mask&128),!!(mask&256),static_cast<unsigned long long>(offset(0x1e70880+0x448)),static_cast<unsigned long long>(offset(0x1df47e0)),static_cast<unsigned long long>(offset(0x315dcd0+0x400+675*8)));fflush(log);
  fprintf(log,"Owned consign listing674 attestation code=%d dispatch=%d parserRva=b40920 rowsPrefix=24\n",code674,dispatch674);fflush(log);
 }
 return mask==511&&code674&&dispatch674;
}
struct ManagerLayout {size_t base{},guard{};};
inline bool ResolveManagerLayout(unsigned char* image,ManagerLayout& out){
 out={};
 // Both branches of the actual B40560 getter must resolve to the same static
 // manager. Use their raw signed RIP displacements, never mental arithmetic
 // or a rounded data address. Read/store of the init guard must agree too.
 if(!Signature(image,0xb4056f,{0x8b,0x05})||!Signature(image,0xb4057c,{0x89,0x05})||
    !Signature(image,0xb40582,{0x48,0x8d,0x1d})||!Signature(image,0xb405a3,{0x48,0x8d,0x05}))return false;
 auto target=[&](size_t at,size_t bytes,size_t displacement){return std::int64_t(at+bytes)+owned_scene_provider::Read<std::int32_t>(image,at+displacement);};
 const auto initBase=target(0xb40582,7,3),readyBase=target(0xb405a3,7,3);
 const auto readGuard=target(0xb4056f,6,2),writeGuard=target(0xb4057c,6,2);
 if(initBase!=readyBase||readGuard!=writeGuard||initBase<=0||initBase>0x3500000-0x450||
    readGuard<initBase+0x450||readGuard>initBase+0x500)return false;
 out={size_t(initBase),size_t(readGuard)};return true;
}
struct UiCache {void* object{};std::uint32_t role{};std::uint64_t epoch{};};
inline UiCache uiCache;
inline void* FindCurrentUi(unsigned char* image,std::uint32_t role,std::uint64_t epoch){
 // Reuse the exact current UObject/GNames schema and page-safe read pass.
 // No writable-code hook, UAC, provider-private member or guessed VM object.
 owned_scene_provider::Registry registry(image);auto pass=registry.BeginReadPass();if(!registry.Refresh())return nullptr;
 auto valid=[&](void* object){
  if(!registry.Readable(object,0x1e0)||registry.Get<void*>(object)!=image+0x1e70880||
   !registry.InstanceOfExact(object,L"MMOGame.MMOUIConsign"))return false;
  auto* movie=registry.Get<void*>(object,0xc0);
  // MMOUIConsign is declared 'within GFxMoviePlayer'. Its native formatter
  // uses this exact reflected instance's +C0 movie pointer, never a capture.
  return registry.Live(movie)&&registry.Get<void*>(object,0x40)==movie;
 };
 if(uiCache.role==role&&uiCache.epoch==epoch&&valid(uiCache.object))return uiCache.object;
 uiCache={};void* found=nullptr;
 for(int i=0;i<registry.count;i++){
  auto* object=registry.Get<void*>(registry.objects,size_t(i)*8);
  if(registry.Get<void*>(object)!=image+0x1e70880||!valid(object))continue;
  if(found)return nullptr;found=object; // Ambiguous stale/current panels fail closed.
 }
 if(found)uiCache={found,role,epoch};return found;
}
struct NativeListEvent {
 void* vtable{};float time{};int id{0xf1};void* list{};int arg0{1},arg1{1},arg2{0},arg3{-1};
};
static_assert(sizeof(NativeListEvent)==40&&offsetof(NativeListEvent,id)==12&&offsetof(NativeListEvent,list)==16);
inline bool InvokeNative(unsigned char* image,void* self,void* ui,unsigned char* manager,const unsigned char* body,int size,std::uint32_t role,std::uint64_t epoch){
 // B40920 clears the supplied list itself, then parses the REAL24B listing
 // model. No temporary page3,675 history parser or manual item-memory copies.
 (void)self;(void)size;
 __try {
  reinterpret_cast<void(__fastcall*)(void*,void*,unsigned,const unsigned char*)>(image+0xb40920)(manager,manager+0xe8,U16(Bytes(body,size),5),body+7);
  if(owned_scene_bridge::session.role!=role||owned_scene_bridge::session.epoch!=epoch||
    GetCurrentThreadId()!=owned_scene_bridge::session.thread||owned_scene_provider::Read<unsigned>(image,0x326c980)!=4||owned_scene_provider::Read<int>(manager,0x10)!=2)return false;
  NativeListEvent event;event.vtable=image+0x1df47e0;event.list=manager+0xe8;
  reinterpret_cast<std::uintptr_t(__fastcall*)(void*,const NativeListEvent*)>(image+0xe2f240)(ui,&event);
  return true;
 } __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
inline bool Handle(unsigned char* image,void* self,Bytes clear,FILE* log){
 const bool retired=clear.size()>=8&&!std::memcmp(clear.data(),"OWNCONS1",8);
 if(!retired&&(clear.size()<8||std::memcmp(clear.data(),"OWNCONS2",8)))return false;
 auto reject=[&](const char* reason){if(log){fprintf(log,"Owned consign selling rejected: %s\n",reason);fflush(log);}return true;};
 if(retired)return reject("retired OWNCONS1 history-model envelope");
 const auto& session=owned_scene_bridge::session;
 if(!image||image!=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr))||self!=image+0x315dcd0||
  !owned_scene_bridge::Enabled()||!session.provider||!session.adapter||!session.thread||GetCurrentThreadId()!=session.thread||
  owned_scene_provider::Read<unsigned>(image,0x326c980)!=4)return reject("owned scene/thread/state");
 View view;if(!Parse(clear,session.role,session.epoch,view))return reject("role/epoch/674-listing/Item19 boundary");
 if(!owned_role_bridge::ModuleIdentity(image,"084cece9319d45d5dcd9702c79d7c78dc922c0ade300c965ed1b32b5d058d26e","c0c1e4921f7f7a2e5bfcc83c10d2749717bdc6126433cd9ef3061a2dd98b84c5"))return reject("module identity");
 if(!NativeSignatures(image,log))return reject("native signatures; see attestation mask");
 // Derive the same manager in both real getter branches without invoking the
 // getter or initializing a page which the user has never opened.
 ManagerLayout layout;if(!ResolveManagerLayout(image,layout))return reject("manager getter RIP schema");
 auto* manager=image+layout.base;
 const bool writable=owned_canonical_roles::Memory(manager,0x450,true);
 const auto initialized=owned_scene_provider::Read<unsigned>(image,layout.guard);
 const auto page=owned_scene_provider::Read<int>(manager,0x10);
 if(!writable||!(initialized&1)||page!=2){
  if(log){fprintf(log,"Owned consign manager boundary: baseRva=%llx stateRva=%llx guardRva=%llx writable=%d initialized=%x page=%d expected=2\n",static_cast<unsigned long long>(layout.base),static_cast<unsigned long long>(layout.base+0x10),static_cast<unsigned long long>(layout.guard),writable,initialized,page);fflush(log);}
  return reject("selling page is not current");
 }
 void* ui=FindCurrentUi(image,view.role,view.epoch);if(!ui)return reject("exact live consign UI/movie");
 auto* controller=owned_scene_provider::Read<void*>(image,0x3089c00+0x81c);
 auto* pawn=owned_scene_provider::Read<void*>(controller,584);
 if(owned_scene_provider::Read<unsigned>(pawn,2728)!=view.role)return reject("current pawn role changed");
 const bool applied=InvokeNative(image,self,ui,manager,view.body.data(),int(view.body.size()),view.role,view.epoch);
 if(log){fprintf(log,"Owned consign selling native-list rows=%u invoked=%d role=%u epoch=%llu; UI acceptance remains user-verified\n",view.rows,applied,view.role,static_cast<unsigned long long>(view.epoch));fflush(log);}
 return true;
}
}

#pragma once
#include "OwnedSceneBridge.h"
#include <array>
#include <span>
#include <set>
#include <vector>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <algorithm>

// Only invoked inside the parent's already authenticated signed12 dispatch.
// This projects a real backend full-state snapshot into the exact Shipping
// manager; the protected MirG392 codec has not populated that manager.
namespace owned_wing_state {
using Bytes=std::span<const unsigned char>;
inline unsigned U16(Bytes b,size_t at){return unsigned(b[at])|(unsigned(b[at+1])<<8);}
inline std::uint32_t U32(Bytes b,size_t at){std::uint32_t v{};std::memcpy(&v,b.data()+at,4);return v;}
inline std::uint64_t U64(Bytes b,size_t at){std::uint64_t v{};std::memcpy(&v,b.data()+at,8);return v;}
inline bool CurrentWing(unsigned id){return id>=39501&&id<=39526;}
struct View {
 std::uint32_t role{},enabled{},current{},level{};
 std::uint64_t epoch{};
 std::array<std::int32_t,3> slots{};
 std::vector<std::int32_t> owned;
 Bytes body{};
};
inline bool Parse(Bytes envelope,std::uint32_t expectedRole,std::uint64_t expectedEpoch,View& out){
 out={};
 if(envelope.size()<52||std::memcmp(envelope.data(),"OWNWING1",8)||U16(envelope,8)!=392||
    U16(envelope,10)!=envelope.size()-24||!expectedRole||expectedRole>=0x10000000u||!expectedEpoch||
    U32(envelope,12)!=expectedRole||U64(envelope,16)!=expectedEpoch)return false;
 auto body=envelope.subspan(24);const auto count=U32(body,24);
 if(count>26||body.size()!=28+size_t(count)*4||U32(body,0)>1||U32(body,8)>60)return false;
 std::set<unsigned> owned,slotted;
 for(unsigned i=0;i<count;++i){const auto id=U32(body,28+i*4);if(!CurrentWing(id)||!owned.insert(id).second)return false;}
 const auto current=U32(body,4);if(current&&!owned.contains(current))return false;
 View v;v.role=expectedRole;v.epoch=expectedEpoch;v.enabled=U32(body,0);v.current=current;v.level=U32(body,8);v.body=body;
 for(unsigned i=0;i<3;++i){const auto id=U32(body,12+i*4);if(id!=0xffffffffu&&id!=0&&(!owned.contains(id)||!slotted.insert(id).second))return false;v.slots[i]=std::int32_t(id);}
 for(unsigned i=0;i<count;++i)v.owned.push_back(std::int32_t(U32(body,28+i*4)));
 // Preserve actual backend level, including zero. First-activation level repair
 // belongs in normal server logic; a UI bridge must never invent progression.
 if(!count&&(current||v.level))return false;
 out=std::move(v);return true;
}
inline bool Signature(unsigned char* image,size_t rva,std::initializer_list<unsigned char> wanted){
 return owned_canonical_roles::Memory(image+rva,wanted.size())&&!std::memcmp(image+rva,wanted.begin(),wanted.size());
}
inline bool NativeSignatures(unsigned char* image){
 return Signature(image,0xb31fe0,{0x40,0x53,0x48,0x83,0xec,0x30,0x48,0xc7,0x44,0x24,0x20,0xfe,0xff,0xff,0xff})&&
        Signature(image,0x6d900,{0x48,0x3b,0xca,0x0f,0x84,0x8f,0x00,0x00,0x00,0x48,0x89,0x5c,0x24,0x08,0x57})&&
        Signature(image,0xc9cf20,{0x48,0x89,0x4c,0x24,0x08,0x57,0x48,0x83,0xec,0x50,0x48,0xc7,0x44,0x24,0x20,0xfe})&&
        Signature(image,0xc0c800,{0x40,0x53,0x48,0x83,0xec,0x30,0x48,0xc7,0x44,0x24,0x20,0xfe,0xff,0xff,0xff})&&
        Signature(image,0x12e4240,{0x48,0x89,0x5c,0x24,0x08,0x57,0x48,0x83,0xec,0x20,0x48,0x83,0xc1,0x10,0x41,0x8b,0xf8,0x8b,0xda})&&
        Signature(image,0x12e2890,{0x48,0x83,0xec,0x28,0x48,0x83,0xc1,0x10,0xe8,0xc3,0x03,0xb5,0xff,0x48,0x85,0xc0})&&
        Signature(image,0xfe8fe0,{0x48,0x83,0xec,0x28,0xba,0x10,0x00,0x00,0x00,0x8b,0xca,0xe8,0x60,0x91,0x09,0xff})&&
        Signature(image,0x82150,{0x48,0x89,0x5c,0x24,0x08,0x57,0x48,0x83,0xec,0x20,0x8b,0xf9})&&
        Signature(image,0x1104c20,{0x48,0x85,0xc9,0x0f,0x84,0x37,0x02,0x00,0x00,0x48,0x89,0x4c,0x24,0x08,0x55})&&
        Signature(image,0xb9b390,{0x8b,0x41,0x0c,0xc3})&&
        // Native request296 sets primary+1C; the registered secondary+8
        // event1AA consumer reads/clears that same byte at secondary+14.
        Signature(image,0xc956b8,{0xc6,0x47,0x1c,0x01})&&
        Signature(image,0xc9f9cc,{0x80,0x7b,0x14,0x00})&&
        Signature(image,0xc9fa02,{0xc6,0x43,0x14,0x00})&&
        owned_scene_provider::Read<void*>(image,0x1df47e0)==image+0xb9b390;
}
inline bool ManagerBase(unsigned char* image,size_t& rva){
 rva=0;
 if(!Signature(image,0xb32002,{0x48,0x8d,0x1d})||!Signature(image,0xb32023,{0x48,0x8d,0x05}))return false;
 const auto a=std::int64_t(0xb32009)+owned_scene_provider::Read<std::int32_t>(image,0xb32005);
 const auto b=std::int64_t(0xb3202a)+owned_scene_provider::Read<std::int32_t>(image,0xb32026);
 if(a!=b||a<=0||a>0x3500000-0x168)return false;rva=size_t(a);return true;
}
inline bool FeatureManagerBase(unsigned char* image,size_t& rva){
 rva=0;
 if(!Signature(image,0xc0c822,{0x48,0x8d,0x1d})||!Signature(image,0xc0c843,{0x48,0x8d,0x05})||
    !Signature(image,0xc0c80f,{0x8b,0x05})||!Signature(image,0xc0c81c,{0x89,0x05}))return false;
 const auto a=std::int64_t(0xc0c829)+owned_scene_provider::Read<std::int32_t>(image,0xc0c825);
 const auto b=std::int64_t(0xc0c84a)+owned_scene_provider::Read<std::int32_t>(image,0xc0c846);
 const auto guardRead=std::int64_t(0xc0c815)+owned_scene_provider::Read<std::int32_t>(image,0xc0c811);
 const auto guardWrite=std::int64_t(0xc0c822)+owned_scene_provider::Read<std::int32_t>(image,0xc0c81e);
 if(a!=b||guardRead!=guardWrite||a<=0||a>0x3500000-0x200||guardRead<a+0x180||guardRead>a+0x240)return false;
 rva=size_t(a);return true;
}
// Native TArray<int32> descriptor, verified independently in6D900 (data/count/
// capacity at0/8/12, element size4, native realloc82190). This is a stack view of
// validated backend values, not a UObject or a replacement allocator.
struct IntArray {const std::int32_t* data{};std::int32_t count{},capacity{};};
static_assert(sizeof(IntArray)==16&&offsetof(IntArray,count)==8&&offsetof(IntArray,capacity)==12);
inline bool ValidArray(unsigned char* p,unsigned maxCount){
 const auto count=owned_scene_provider::Read<int>(p,8),cap=owned_scene_provider::Read<int>(p,12);
 const auto data=owned_scene_provider::Read<void*>(p);
 return count>=0&&unsigned(count)<=maxCount&&cap>=count&&cap<=4096&&
        ((!cap&&!data)||(cap&&data&&owned_canonical_roles::Memory(data,size_t(cap)*4,true)));
}
inline bool Matches(unsigned char* manager,const View& v){
 if(owned_scene_provider::Read<unsigned>(manager,0x164)!=v.enabled||
    owned_scene_provider::Read<unsigned>(manager,0x10)!=v.current||
    owned_scene_provider::Read<unsigned>(manager,0x14)!=v.level||
    owned_scene_provider::Read<int>(manager,0x28)!=3||owned_scene_provider::Read<int>(manager,0x38)!=int(v.owned.size()))return false;
 auto* slots=owned_scene_provider::Read<std::int32_t*>(manager,0x20);auto* owned=owned_scene_provider::Read<std::int32_t*>(manager,0x30);
 if(!owned_canonical_roles::Memory(slots,12)||!std::equal(v.slots.begin(),v.slots.end(),slots))return false;
 return v.owned.empty()||(owned_canonical_roles::Memory(owned,v.owned.size()*4)&&std::equal(v.owned.begin(),v.owned.end(),owned));
}
inline void* CurrentMenu(unsigned char* image){
 owned_scene_provider::Registry r(image);auto pass=r.BeginReadPass();if(!r.Refresh())return nullptr;
 void* found=nullptr;
 for(int i=0;i<r.count;++i){auto* o=r.Get<void*>(r.objects,size_t(i)*8);
  if(r.Get<void*>(o)!=image+0x1f07730||!r.InstanceOfExact(o,L"MMOGame.MMOUIMenuBar"))continue;
  if(!r.Readable(o,0xc8))return nullptr;auto* movie=r.Get<void*>(o,0xc0);
  if(!r.Live(movie)||r.Get<void*>(o,0x40)!=movie)return nullptr;
  if(found)return nullptr;found=o;
 }
 return found;
}
struct Applied {
 std::uint32_t role{},menuMap{};std::uint64_t epoch{};
 std::vector<unsigned char> body;bool menuQueued{};
 void* menu{};void* movie{};
};
inline Applied applied;
struct NativeEvent {void* vtable{};float delay{};int id{};};
static_assert(sizeof(NativeEvent)==16&&offsetof(NativeEvent,delay)==8&&offsetof(NativeEvent,id)==12);
inline bool QueueWingUi(unsigned char* image){
 auto* event=reinterpret_cast<NativeEvent*(__fastcall*)(unsigned,unsigned)>(image+0x82150)(16,16);
 if(!event)return false;
 event->vtable=image+0x1df47e0;event->delay=0.1f;event->id=0x1aa;
 // Same native allocated event/ownership contract as genuine activation395.
 reinterpret_cast<void(__fastcall*)(NativeEvent*)>(image+0x1104c20)(event);return true;
}
inline bool Invoke(unsigned char* image,unsigned char* manager,unsigned char* features,const View& v,bool& duplicate,bool& menuRefreshed,bool& pendingOpen,bool& nativeOpenQueued){
 duplicate=false;menuRefreshed=false;pendingOpen=false;nativeOpenQueued=false;
 __try {
  // A queued event is not proof that a later scene's menu/movie consumed it.
  // Recheck live UObject/movie identity on each real signed Wing snapshot.
  auto* menu=CurrentMenu(image);
  auto* movie=menu?owned_scene_provider::Read<void*>(menu,0xc0):nullptr;
  const bool sameMenu=menu&&applied.menu==menu&&applied.movie==movie&&
     applied.menuMap==owned_scene_bridge::session.currentMap;
  const bool sameSnapshot=applied.role==v.role&&applied.epoch==v.epoch&&applied.body.size()==v.body.size()&&
     !std::memcmp(applied.body.data(),v.body.data(),v.body.size());
  auto readFeature=reinterpret_cast<int(__fastcall*)(void*,int)>(image+0x12e2890);
  const bool stateChanged=!sameSnapshot||!Matches(manager,v),featureChanged=readFeature(features,12)!=int(v.enabled);
  pendingOpen=owned_scene_provider::Read<unsigned char>(manager,0x1c)!=0;
  if(!stateChanged&&!featureChanged){
   duplicate=true;if(!pendingOpen&&applied.menuQueued&&sameMenu){menuRefreshed=true;return true;}
  }
  if(stateChanged){
   IntArray slots{v.slots.data(),3,3},owned{v.owned.data(),int(v.owned.size()),int(v.owned.size())};
   auto copy=reinterpret_cast<void(__fastcall*)(void*,const IntArray*)>(image+0x6d900);
   copy(manager+0x20,&slots);copy(manager+0x30,&owned);
   std::memcpy(manager+0x10,&v.current,4);std::memcpy(manager+0x14,&v.level,4);std::memcpy(manager+0x164,&v.enabled,4);
   if(!Matches(manager,v))return false;
  }
  if(featureChanged){
   // Native system12 is the actual Wing menu/usage gate. Project only this
   // real source field, not a fabricated 32-system enable mask or realm type.
   reinterpret_cast<void(__fastcall*)(void*,int,int)>(image+0x12e4240)(features,12,int(v.enabled));
   if(readFeature(features,12)!=int(v.enabled))return false;
  }
  // A real296 reply may repeat the exact login snapshot. It still completes
  // the user's pending native open; data equality is not reply completion.
  // Queue once for this response, retain native ownership/clearing of pending.
  if(stateChanged||pendingOpen){if(!QueueWingUi(image))return false;nativeOpenQueued=pendingOpen;}
  // Native InitMenuSlot queues its own correctly allocated19F/0.2s event.
  // No stack event escapes into an async queue. The standard level/realm
  // filters are retained by the real subsequent menu refresh.
  if(owned_scene_provider::Read<void*>(image,0x1f07730+0x470)==image+0xfe8fe0){
   if(menu){
    reinterpret_cast<void(__fastcall*)(void*)>(image+0xfe8fe0)(menu);menuRefreshed=true;
    applied.menu=menu;applied.movie=movie;applied.menuMap=owned_scene_bridge::session.currentMap;
   }
  }
  return true;
 } __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
inline bool Handle(unsigned char* image,void* self,Bytes clear,FILE* log){
 if(clear.size()<8||std::memcmp(clear.data(),"OWNWING1",8))return false;
 auto reject=[&](const char* why){if(log){fprintf(log,"Owned wing full state rejected: %s\n",why);fflush(log);}return true;};
 const auto& session=owned_scene_bridge::session;
 if(!image||image!=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr))||self!=image+0x315dcd0||
    !owned_scene_bridge::Enabled()||!session.provider||!session.adapter||!session.thread||GetCurrentThreadId()!=session.thread)return reject("owned scene/thread");
 const auto state=owned_scene_provider::Read<unsigned>(image,0x326c980);if(state!=3&&state!=4)return reject("scene state");
 View v;if(!Parse(clear,session.role,session.epoch,v))return reject("full snapshot/selected role/epoch");
 if(!owned_role_bridge::ModuleIdentity(image,"084cece9319d45d5dcd9702c79d7c78dc922c0ade300c965ed1b32b5d058d26e","c0c1e4921f7f7a2e5bfcc83c10d2749717bdc6126433cd9ef3061a2dd98b84c5")||!NativeSignatures(image))return reject("module/native schema");
 auto* controller=owned_scene_provider::Read<void*>(image,0x3089c00+0x81c);auto* pawn=owned_scene_provider::Read<void*>(controller,584);
 if(owned_scene_provider::Read<unsigned>(pawn,2728)!=v.role)return reject("current pawn role changed");
 size_t rva=0,featureRva=0;if(!ManagerBase(image,rva)||!FeatureManagerBase(image,featureRva))return reject("derived manager getter");
 auto* manager=image+rva;
 auto* features=image+featureRva;
 if(!owned_canonical_roles::Memory(manager,0x168,true)||!owned_canonical_roles::Memory(features,0x180,true))return reject("manager writable range");
 // Invoke its verified getter for normal native singleton initialization.
 auto* actual=reinterpret_cast<unsigned char*(__fastcall*)()>(image+0xb31fe0)();
 auto* actualFeatures=reinterpret_cast<unsigned char*(__fastcall*)()>(image+0xc0c800)();
 if(actual!=manager||actualFeatures!=features||owned_scene_provider::Read<void*>(manager)!=image+0x1de64d0||
    !ValidArray(manager+0x20,3)||!ValidArray(manager+0x30,26))return reject("native manager/array ABI");
 const auto beforeLevel=owned_scene_provider::Read<unsigned>(manager,0x14),beforeOpen=owned_scene_provider::Read<unsigned>(manager,0x164);
 const auto beforeCount=owned_scene_provider::Read<int>(manager,0x38);
 bool duplicate=false,menu=false,pending=false,nativeOpenQueued=false;const bool ok=Invoke(image,manager,features,v,duplicate,menu,pending,nativeOpenQueued);
 if(ok){applied.role=v.role;applied.epoch=v.epoch;applied.body.assign(v.body.begin(),v.body.end());applied.menuQueued=menu;}
 if(log){fprintf(log,"Owned wing full state applied=%d duplicate=%d menuRefreshed=%d pending=%d nativeOpenQueued=%d role=%u epoch=%llu open=%u->%u level=%u->%u owned=%d->%zu current=%u; authoritative backend data, GUI by user\n",ok,duplicate,menu,pending,nativeOpenQueued,v.role,static_cast<unsigned long long>(v.epoch),beforeOpen,v.enabled,beforeLevel,v.level,beforeCount,v.owned.size(),v.current);fflush(log);}
 return true;
}
}

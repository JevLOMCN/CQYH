#pragma once
#include "OwnedSceneBridge.h"
#include <set>
#include <cstdio>

// Native wing393 rebuilds the actor's attachment translations (C40).
// A live rider needs the complete original F30 mount appearance refresh.
// Keep the native signed decoder and wing update; do not invent coordinates,
// toggle riding, or send a second spell / mount request.
namespace owned_mounted_wing {
inline bool Signature(unsigned char* image,size_t at,std::initializer_list<unsigned char> bytes){
 return owned_canonical_roles::Memory(image+at,bytes.size())&&!std::memcmp(image+at,bytes.begin(),bytes.size());
}
inline bool NativeMatches(unsigned char* image){
 return Signature(image,0xd049d0,{0x48,0x85,0xd2,0x0f,0x84,0x0d,0x01,0x00,0x00})&&
        Signature(image,0x10ffac0,{0x48,0x83,0xec,0x28,0xe8,0xb7,0xa5,0xff,0xff,0x48,0x8b,0xc8,0x48,0x83,0xc4,0x28})&&
        Signature(image,0x126ebc1,{0x48,0x8b,0x8e,0x90,0x09,0x00,0x00,0x48,0x8b,0x01,0xff,0x90,0x88,0x02,0x00,0x00})&&
        Signature(image,0x126f3e3,{0x4c,0x8b,0x1e,0x48,0x8b,0xce,0x41,0xff,0x93,0x30,0x0c,0x00,0x00});
}
inline bool Executable(unsigned char* image,void* pointer){
 const auto p=reinterpret_cast<std::uintptr_t>(pointer),base=reinterpret_cast<std::uintptr_t>(image);
 if(p<base+0x1000||p>=base+0x1000+26407372)return false;
 MEMORY_BASIC_INFORMATION info{};
 return VirtualQuery(pointer,&info,sizeof(info))&&info.State==MEM_COMMIT&&
        !(info.Protect&(PAGE_NOACCESS|PAGE_GUARD))&&
        (info.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY));
}
struct Binding {
 empty_ui::Metadata meta;
 void* adjustFunction{};
 std::array<void*,4> properties{};
 bool ready{};
 bool Validate(unsigned char* image,FILE* log){
  meta.image=image;if(!meta.Refresh())return false;
  const std::array<empty_ui::Metadata::Need,4> schema{{
   {L"mmogame.mmoactor.mountinfo",L"ObjectProperty",empty_ui::Metadata::Kind::Property,0x990,8,1},
   {L"mmogame.mount.skelmeshcomponent",L"",empty_ui::Metadata::Kind::Property,0x60,8,1},
   {L"mmogame.mount.mountid",L"IntProperty",empty_ui::Metadata::Kind::Property,0x68,4,1},
   {L"mmogame.mount.actor",L"ObjectProperty",empty_ui::Metadata::Kind::Property,0x74,8,1}
  }};
  auto fieldMatches=[&](void* field,size_t i){
   if(!meta.MatchOne(field,schema[i]))return false;
   const auto klass=meta.ObjectName(meta.Get<void*>(field,0x50));
   return i!=1||klass==L"ObjectProperty"||klass==L"ComponentProperty";
  };
  if(ready){
   for(size_t i=0;i<schema.size();++i)if(!fieldMatches(properties[i],i)){ready=false;break;}
   if(ready&&meta.Live(adjustFunction))return true;
  }
  ready=false;properties={};adjustFunction=nullptr;
  const std::set<std::wstring> tails{L"mountinfo",L"skelmeshcomponent",L"mountid",L"actor",L"adjustselfforactor"};
  std::unordered_set<std::uint64_t> keys;for(const auto& name:tails)keys.insert(meta.NameKey(name));
  for(int i=0;i<meta.objectCount;++i){
   auto* object=meta.objects[i];if(!meta.Read(object,0x60))continue;
   const auto name=meta.Get<int>(object,0x48);
   if(name<0||name>=meta.nameCount||!meta.NameMayMatch(static_cast<unsigned char*>(meta.names[name]),keys))continue;
   const auto path=meta.Lower(meta.Path(object));
   for(size_t j=0;j<schema.size();++j)if(path==schema[j].path&&fieldMatches(object,j))properties[j]=object;
   if(path==L"mmogame.mount.adjustselfforactor"&&
      meta.ObjectName(meta.Get<void*>(object,0x50))==L"Function"&&
      (meta.Get<unsigned>(object,0xe0)&0x400)&&meta.Get<unsigned short>(object,0xf2)==0){
    auto* exec=static_cast<unsigned char*>(meta.Get<void*>(object,0x100));
    if(!Executable(image,exec)||!meta.Read(exec,128))continue;
    // The reflected, parameter-free native executor must call the exact F30
    // virtual slot. A changed client ABI disables the repair instead.
    for(size_t at=0;at+6<=128;++at)if(exec[at]==0xff&&(exec[at+1]==0x90||exec[at+1]==0xa0)&&
       exec[at+2]==0x88&&exec[at+3]==2&&exec[at+4]==0&&exec[at+5]==0){adjustFunction=object;break;}
   }
  }
  ready=adjustFunction!=nullptr;
  for(auto* p:properties)ready=ready&&p!=nullptr;
  if(log){std::fprintf(log,"Mounted wing native binding: valid=%d method=%d fields=%d%d%d%d\n",ready,adjustFunction!=nullptr,
   properties[0]!=nullptr,properties[1]!=nullptr,properties[2]!=nullptr,properties[3]!=nullptr);std::fflush(log);}
  return ready;
 }
};
inline Binding binding;
inline unsigned logged{};
inline std::uint64_t failedEpoch{};
inline void Repair(unsigned char* image,void* self,std::uint32_t role,FILE* log){
 const auto& scene=owned_scene_bridge::session;
 if(!role||role>=0x10000000u||self!=image+0x315dcd0||scene.thread!=GetCurrentThreadId()||
    !scene.epoch||!scene.role||empty_ui::Field<unsigned>(image,0x326c980)!=4||!NativeMatches(image))return;
 // A changed ABI must not trigger a reflection scan on every wing event.
 if(failedEpoch==scene.epoch)return;
 if(!binding.Validate(image,log)){failedEpoch=scene.epoch;return;}
 auto& m=binding.meta;
 // Use the same real actor lookup as native393 after its authenticated decoder.
 auto* actor=reinterpret_cast<void*(__fastcall*)(void*,unsigned)>(image+0x10ffac0)(image+0x3089c00,role);
 if(!m.Live(actor)||m.Get<unsigned>(actor,0xaa8)!=role)return;
 auto* mount=m.Get<void*>(actor,0x990);
 if(!m.Live(mount)||m.Path(m.Get<void*>(mount,0x50))!=L"MMOGame.Mount"||
    m.Get<void*>(mount,0x74)!=actor)return;
 auto* data=m.Get<void*>(actor,0x660);
 if(!m.Read(data,0x244)||!m.Live(m.Get<void*>(mount,0x60)))return;
 // ActorAttribute.MountID is the real riding state. Mount.MountID is an
 // unused/default-zero member in this version's InitMount script.
 const unsigned id=m.Get<unsigned>(data,0x240);
 if(id==0||id>255)return;
 auto* table=m.Get<unsigned char*>(actor,0);
 auto* refresh=m.Get<void*>(table,0xf30);
 if(refresh!=image+0x126ea90||!Executable(image,refresh)||
    !Signature(image,0x126ea90,{0x48,0x8b,0xc4,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56}))return;
 // AdjustSelfForActor only rescales the mount. Run the original complete
 // mount appearance path to restore rider attachment/collision afterwards.
 // Native argument3=1 is its appearance-only branch: it skips writing the
 // authoritative riding ID and skips local riding/control notifications.
 reinterpret_cast<void(__fastcall*)(void*,int,int)>(refresh)(actor,int(id),1);
 if(log&&logged++<24){std::fprintf(log,"Mounted wing rider appearance refreshed: role=%u mount=%d native-rva=%llx; same ID, no extra ride request\n",
  role,id,static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(refresh)-reinterpret_cast<std::uintptr_t>(image)));std::fflush(log);}
}
}

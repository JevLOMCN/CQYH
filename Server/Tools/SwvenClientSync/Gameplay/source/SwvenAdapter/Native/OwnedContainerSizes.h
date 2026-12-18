#pragma once
#include "SceneBoundaryProvider.h"
#include "Attribute14BoundaryProvider.h"

// Applies the authenticated backend's nine container capacities to the actual
// current ItemManager. Never creates items, changes slots or guesses VM bytes.
namespace owned_container_sizes {
inline bool Apply(unsigned char* image,owned_canonical_roles::Bytes b,FILE* log){
 using namespace owned_scene_provider;using owned_canonical_roles::Memory;
 if(b.size()!=11||owned_canonical_roles::U16(b,0)!=15)return false;
 Registry registry(image);if(!registry.Refresh())return false;auto pass=registry.BeginReadPass();
 void* ownerProperty=nullptr;void* capacityProperty=nullptr;
 for(int i=0;i<registry.count;++i){auto* p=registry.objects[i];if(!registry.Live(p))continue;
  const auto name=registry.ObjectName(p);
  if(name==L"ItemManager"&&registry.Path(p)==L"MMOGame.MMOActor.ItemManager")ownerProperty=p;
  else if(name==L"CurCapacity"&&registry.Path(p)==L"MMOGame.ItemManager.CurCapacity")capacityProperty=p;
 }
 if(!ownerProperty||!capacityProperty||registry.ClassName(ownerProperty)!=L"ObjectProperty"||registry.Get<unsigned>(ownerProperty,0x9c)!=0x99c||
    registry.Get<unsigned>(ownerProperty,0x7c)!=8||registry.Get<unsigned>(ownerProperty,0x78)!=1||
    registry.ClassName(capacityProperty)!=L"ArrayProperty"||registry.Get<unsigned>(capacityProperty,0x7c)!=16||registry.Get<unsigned>(capacityProperty,0x78)!=1)return false;
 auto* inner=registry.Get<void*>(capacityProperty,0xb8);
 if(!registry.Live(inner)||registry.ClassName(inner)!=L"IntProperty"||registry.Get<unsigned>(inner,0x7c)!=4||registry.Get<unsigned>(inner,0x78)!=1||registry.Get<void*>(inner,0x40)!=capacityProperty)return false;
 const auto offset=registry.Get<unsigned>(capacityProperty,0x9c);if(offset<0x60||offset>0x1000)return false;
 auto* controller=Read<void*>(image,0x3089c00+0x81c);auto* pawn=Read<void*>(controller,0x248);auto* manager=Read<void*>(pawn,0x99c);
 if(!registry.InstanceOfExact(manager,L"MMOGame.ItemManager")||!Memory(static_cast<unsigned char*>(manager)+offset,16,true))return false;
 auto& array=*reinterpret_cast<owned_canonical_roles::Array*>(static_cast<unsigned char*>(manager)+offset);
 if(!array.data&&!array.count&&!array.capacity){
  if(!owned_attribute14_provider::ExecutableSignature(image,0x82190,owned_attribute14_provider::kRealloc))return false;
  using Allocate=void*(__fastcall*)(void*,unsigned,unsigned);void* data=reinterpret_cast<Allocate>(image+0x82190)(nullptr,9*4,8);if(!data)return false;
  std::memset(data,0,9*4);array.data=data;array.count=9;array.capacity=9;
 }else if(array.count<9||array.count>103||array.capacity<array.count||array.capacity>4096||!Memory(array.data,size_t(array.count)*4,true))return false;
 // Initialisation is atomic after all identity/shape checks; unrelated capacities
 // for trade/profile/guild remain unchanged when the native array is larger.
 for(unsigned i=0;i<9;++i)static_cast<int*>(array.data)[i]=b[2+i];
 fprintf(log,"Canonical container sizes applied: equipped=%u bag=%u bank=%u resource=%u; actual ItemManager only\n",b[2],b[3],b[4],b[9]);fflush(log);return true;
}
}

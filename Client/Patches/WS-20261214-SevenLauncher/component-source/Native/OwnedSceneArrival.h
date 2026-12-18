#pragma once
#include "SceneBoundaryProvider.h"
#include "Attribute14BoundaryProvider.h"

namespace owned_scene_arrival {
using namespace owned_scene_provider;
using owned_canonical_roles::Memory;using owned_canonical_roles::U16;using owned_canonical_roles::U32;
using Bytes=owned_canonical_roles::Bytes;
inline void* Property(Registry& r,std::wstring_view path,std::wstring_view kind,unsigned size){
 const auto shortName=path.substr(path.find_last_of(L'.')+1);
 for(int i=0;i<r.count;++i){auto p=r.objects[i];if(!r.Live(p)||r.ObjectName(p)!=shortName||r.ClassName(p)!=kind)continue;
  if(r.Path(p)==path&&r.Get<unsigned>(p,0x7c)==size&&r.Get<unsigned>(p,0x78)==1)return p;
 }return nullptr;
}
inline void* Function(Registry& r,std::wstring_view path,unsigned bytes){
 const auto shortName=path.substr(path.find_last_of(L'.')+1);
 for(int i=0;i<r.count;++i){auto p=r.objects[i];if(!r.Live(p)||r.ObjectName(p)!=shortName||r.ClassName(p)!=L"Function")continue;
  if(r.Path(p)==path&&(bytes==~0u||r.Get<unsigned short>(p,0xf2)==bytes)&&r.Get<unsigned short>(p,0xf4)==0xffff)return p;
 }return nullptr;
}
inline void* ObjectField(Registry& r,void* owner,void* field){
 if(!r.Live(owner)||!field)return nullptr;auto offset=r.Get<unsigned>(field,0x9c);
 if(offset<0x60||offset>0x10000)return nullptr;return r.Get<void*>(owner,offset);
}
inline bool JumpParams(Registry& r,void* function,const owned_scene_begin::Vec3& center,bool notifyServer,std::vector<unsigned char>& params){
 auto* location=Property(r,L"MMOGame.MMOGame.StartLongJump.TargetLocation",L"StructProperty",12);
 auto* notify=Property(r,L"MMOGame.MMOGame.StartLongJump.NotifyServerWhenFinish",L"BoolProperty",4);
 auto* same=Property(r,L"MMOGame.MMOGame.StartLongJump.SameScene",L"BoolProperty",4);
 if(!location||!notify||!same||r.Get<void*>(location,0x40)!=function||r.Get<void*>(notify,0x40)!=function||r.Get<void*>(same,0x40)!=function)return false;
 auto bytes=r.Get<unsigned short>(function,0xf2);auto positionAt=r.Get<unsigned>(location,0x9c),notifyAt=r.Get<unsigned>(notify,0x9c),sameAt=r.Get<unsigned>(same,0x9c);
 auto notifyMask=r.Get<unsigned>(notify,0xb8),sameMask=r.Get<unsigned>(same,0xb8);
 if(bytes<16||bytes>32||positionAt!=0||notifyAt<12||sameAt<12||notifyAt+4>bytes||sameAt+4>bytes||!notifyMask||!sameMask||
    (notifyMask&(notifyMask-1))||(sameMask&(sameMask-1))||(notifyAt==sameAt&&(notifyMask&sameMask)))return false;
 params.assign(bytes,0);std::memcpy(params.data(),&center,12);
 if(notifyServer)std::memcpy(params.data()+notifyAt,&notifyMask,4);
 unsigned value=0;std::memcpy(&value,params.data()+sameAt,4);value|=sameMask;std::memcpy(params.data()+sameAt,&value,4);return true;
}
inline bool Signature(unsigned char* image,std::uintptr_t rva,const std::array<unsigned char,16>& expected){
 return owned_attribute14_provider::ExecutableSignature(image,rva,expected);
}
inline bool Arrival(unsigned char* image,Bytes b,unsigned selectedRole,unsigned expectedMap,owned_scene_begin::Boundary& boundary,FILE* log){
 if(b.size()!=17||U16(b,0)!=39||U32(b,2)!=expectedMap||!U32(b,6)||!selectedRole)return false;
 Registry r(image);if(!r.Refresh())return false;auto pass=r.BeginReadPass();
 auto* controller=Read<void*>(image,0x3089c00+0x81c);auto* pawn=Read<void*>(controller,0x248);
 if(!r.Live(controller)||!r.Live(pawn)||Read<unsigned>(pawn,2728)!=selectedRole)return false;
 const auto state=Read<unsigned>(image,0x326c980);if(state!=3&&state!=4)return false;
 auto* enter=Function(r,L"MMOGame.MMOActor.EnterGame",0);
 auto* onEnter=Function(r,L"MMOGame.MMOPlayerController.OnEnterScene",0);
 auto* jump=Function(r,L"MMOGame.MMOGame.StartLongJump",~0u);
 auto* worldProp=Property(r,L"Engine.Actor.WorldInfo",L"ObjectProperty",8);
 auto* gameProp=Property(r,L"Engine.WorldInfo.Game",L"ObjectProperty",8);
 auto* world=ObjectField(r,controller,worldProp);auto* game=ObjectField(r,world,gameProp);
 if(!enter||!onEnter||!jump||!r.InstanceOfExact(game,L"MMOGame.MMOGame")){
  fprintf(log,"Arrival metadata unavailable: EnterGame=%d OnEnterScene=%d StartLongJump=%d WorldInfo=%d Game=%d actualGameClass=%ls\n",!!enter,!!onEnter,!!jump,!!world,!!game,r.ClassName(game).c_str());fflush(log);return false;
 }
 if(!Signature(image,0xb98e0,{{0x40,0x55,0x41,0x55,0x41,0x56,0x48,0x81,0xec,0xb0,0x00,0x00,0x00,0x48,0x8d,0x6c}})||
    !Signature(image,0x1127530,{{0x40,0x53,0x48,0x83,0xec,0x30,0x3b,0x0d,0x44,0x54,0x14,0x02,0x8b,0xd9,0x48,0xc7}}))return false;
 float height=0;if(!boundary.getActualCollisionHeight||!boundary.getActualCollisionHeight(pawn,height))return false;
 owned_scene_begin::Begin destination;destination.x=U16(b,11);destination.y=U16(b,13);destination.z=U16(b,15);
 auto center=owned_scene_begin::Foot(destination);center.z+=height;
 if(!std::isfinite(center.x)||!std::isfinite(center.y)||!std::isfinite(center.z)||!Memory(image+0x3089c00+0x1f0c,12,true))return false;
 std::vector<unsigned char> jumpParams;if(!JumpParams(r,jump,center,false,jumpParams)){
  fprintf(log,"Arrival rejected StartLongJump reflected parameter layout: params=%u\n",unsigned(r.Get<unsigned short>(jump,0xf2)));fflush(log);return false;
 }
 // The real backend sent ENTER only after this client's normal LoadFinish.
 // This is the original native scene-entry sequence, not a synthetic InGame.
 using Event=void(__fastcall*)(void*,void*,void*,void*);auto event=reinterpret_cast<Event>(image+0xb98e0);
 event(pawn,enter,nullptr,nullptr);
 if(state==3)reinterpret_cast<void(__fastcall*)(int)>(image+0x1127530)(4);
 std::memcpy(image+0x3089c00+0x1f0c,&center,12);
 event(game,jump,jumpParams.data(),nullptr);event(controller,onEnter,nullptr,nullptr);
 fprintf(log,"Canonical actual ENTER: map=%u instance=%u xyz=%u/%u/%u; native EnterGame/StartLongJump/OnEnterScene invoked after real server acknowledgement\n",expectedMap,U32(b,6),destination.x,destination.y,destination.z);fflush(log);return true;
}
inline bool Change(unsigned char* image,Bytes b,owned_scene_begin::Boundary& boundary,FILE* log){
 if(b.size()!=23||U16(b,0)!=41||!U32(b,6)||!U32(b,10)||b[22]>1)return false;
 const auto state=Read<unsigned>(image,0x326c980);if(state!=3&&state!=4)return false;
 if(!Signature(image,0x1127f80,{{0x48,0x8b,0xc4,0x55,0x48,0x8b,0xec,0x48,0x81,0xec,0x80,0,0,0,0x48,0xc7}})||
    !Signature(image,0x1127530,{{0x40,0x53,0x48,0x83,0xec,0x30,0x3b,0x0d,0x44,0x54,0x14,0x02,0x8b,0xd9,0x48,0xc7}}))return false;
 auto* controller=Read<void*>(image,0x3089c00+0x81c);auto* pawn=Read<void*>(controller,0x248);
 float height=0;if(!boundary.getActualCollisionHeight||!boundary.getActualCollisionHeight(pawn,height))return false;
 owned_scene_begin::Begin destination;destination.x=U16(b,14);destination.y=U16(b,16);destination.z=U16(b,18);
 auto center=owned_scene_begin::Foot(destination);
 if(!std::isfinite(center.x)||!std::isfinite(center.y)||!std::isfinite(center.z))return false;
 Registry r(image);if(!r.Refresh())return false;auto pass=r.BeginReadPass();
 auto* mapProperty=Property(r,L"MMOGame.MMOPlayerController.CurMapID",L"IntProperty",4);
 if(!mapProperty||!r.Live(controller))return false;const auto mapOffset=r.Get<unsigned>(mapProperty,0x9c);if(mapOffset<0x60||mapOffset>0x10000)return false;
 if(Read<unsigned>(controller,mapOffset)==U32(b,6)){
  auto* worldProp=Property(r,L"Engine.Actor.WorldInfo",L"ObjectProperty",8);auto* gameProp=Property(r,L"Engine.WorldInfo.Game",L"ObjectProperty",8);
  auto* world=ObjectField(r,controller,worldProp);auto* game=ObjectField(r,world,gameProp);auto* jump=Function(r,L"MMOGame.MMOGame.StartLongJump",~0u);
  std::vector<unsigned char> params;if(!r.InstanceOfExact(game,L"MMOGame.MMOGame")||!jump||!JumpParams(r,jump,center,true,params))return false;
  if(!Signature(image,0xb98e0,{{0x40,0x55,0x41,0x55,0x41,0x56,0x48,0x81,0xec,0xb0,0,0,0,0x48,0x8d,0x6c}}))return false;
  using Event=void(__fastcall*)(void*,void*,void*,void*);reinterpret_cast<Event>(image+0xb98e0)(game,jump,params.data(),nullptr);
  fprintf(log,"Canonical same-map CHANGE: map=%u; normal StartLongJump notifies server on completion\n",U32(b,6));fflush(log);return true;
 }
 reinterpret_cast<void(__fastcall*)(int)>(image+0x1127530)(3);
 using Teleport=void(__fastcall*)(void*,int,const owned_scene_begin::Vec3*,int);
 reinterpret_cast<Teleport>(image+0x1127f80)(image+0x3089c00,int(U32(b,6)),&center,owned_scene_begin::Yaw(U16(b,20)));
 fprintf(log,"Canonical CHANGE: map=%u instance=%u; normal Loading/Teleport requested, await actual LoadFinish and ENTER\n",U32(b,6),U32(b,10));fflush(log);return true;
}
}

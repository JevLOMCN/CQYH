#pragma once
#include "OwnedSceneBridge.h"
#include <atomic>
#include <map>
#include <string>
#include <sstream>
// Bounded diagnostics only: original native dispatch/result and all game state stay unchanged.
namespace owned_sorcerer_diagnostic {
using Handler=uintptr_t(__fastcall*)(void*,const unsigned char*,int);
inline Handler original=nullptr;inline FILE* output=nullptr;inline unsigned char* image=nullptr;
inline std::atomic<unsigned long long> lastLog{0};
struct Meta {int offset=-1,size=0;unsigned mask=0;};
inline std::map<std::wstring,Meta> fields;inline bool metadataReady=false;
inline bool Signature(){static const unsigned char sig[]={0x4c,0x8b,0xdc,0x41,0x54,0x41,0x55,0x41,0x56,0x48,0x81,0xec,0x80,0x00,0x00,0x00};return owned_canonical_roles::Memory(image+0xcce960,sizeof(sig))&&!memcmp(image+0xcce960,sig,sizeof(sig));}
inline void WarmMetadata(){
 owned_scene_provider::Registry r(image);if(!r.Refresh())return;auto pass=r.BeginReadPass();
 for(int i=0;i<r.count;++i){auto* o=r.objects[i];if(!r.Live(o))continue;auto n=r.ObjectName(o);
  if(n!=L"CurrentRequestAbilityId"&&n!=L"CurrentRequestAbilitySerialId"&&n!=L"CurrentAbilityState"&&n!=L"PlayingAnim"&&n!=L"AttitudeType"&&n!=L"AttitudeTypeLast"&&n!=L"IsMale"&&n!=L"Abilities"&&n!=L"SpellCommonAttribute"&&n!=L"bClientPlayFirst"&&n!=L"MeshChangeAnimController"&&n!=L"CurrentModelTypeIdx")continue;
  auto cls=r.ClassName(o);if(cls!=L"IntProperty"&&cls!=L"ByteProperty"&&cls!=L"NameProperty"&&cls!=L"BoolProperty"&&cls!=L"ArrayProperty"&&cls!=L"StructProperty"&&cls!=L"ObjectProperty")continue;
  if(!r.Readable(o,0xa4)||r.Get<int>(o,0x78)!=1)continue;int off=r.Get<int>(o,0x9c),size=r.Get<int>(o,0x7c);if(off<0||off>0x4000||size<1||size>0x4000)continue;
  auto path=owned_scene_provider::Lower(r.Path(o));if(path.rfind(L"mmogame.mmoactor.",0)!=0&&path.rfind(L"mmogame.mmoplayer.",0)!=0&&path.rfind(L"mmogame.mmoability.",0)!=0)continue;
  unsigned mask=cls==L"BoolProperty"?r.Get<unsigned>(o,0xa0):0;if(mask&&(mask&(mask-1)))mask=0;
  fields[path]={off,size,mask};
 }
 metadataReady=fields.contains(L"mmogame.mmoactor.currentrequestabilityid");
}
inline Meta Find(const wchar_t* path){auto i=fields.find(path);return i==fields.end()?Meta{}:i->second;}
inline int Int(owned_scene_provider::Registry& r,void* p,const wchar_t* path){auto m=Find(path);if(m.offset<0||m.size!=4||!r.Readable(static_cast<unsigned char*>(p)+m.offset,4))return -1;return r.Get<int>(p,m.offset);}
inline int Byte(owned_scene_provider::Registry& r,void* p,const wchar_t* path){auto m=Find(path);if(m.offset<0||m.size!=1||!r.Readable(static_cast<unsigned char*>(p)+m.offset,1))return -1;return r.Get<unsigned char>(p,m.offset);}
inline int Bool(owned_scene_provider::Registry& r,void* p,const wchar_t* path){auto m=Find(path);if(m.offset<0||m.size!=4||!m.mask||!r.Readable(static_cast<unsigned char*>(p)+m.offset,4))return -1;return !!(r.Get<unsigned>(p,m.offset)&m.mask);}
inline std::wstring Name(owned_scene_provider::Registry& r,void* p,const wchar_t* path){auto m=Find(path);if(m.offset<0||m.size!=8||!r.Readable(static_cast<unsigned char*>(p)+m.offset,8))return L"?";int id=r.Get<int>(p,m.offset),num=r.Get<int>(p,m.offset+4);auto n=r.Name(id);if(num>0)n+=L"_"+std::to_wstring(num-1);return n;}
inline void* OwnPawn(owned_scene_provider::Registry& r,unsigned expected){
 if(!expected||expected!=owned_scene_bridge::session.role||!owned_scene_bridge::session.epoch)return nullptr;
 auto* c=r.Get<void*>(image,0x3089c00+0x81c);auto* p=r.Get<void*>(c,584);
 if(!r.InstanceOfExact(c,L"MMOGame.MMOPlayerController")||!r.InstanceOfExact(p,L"MMOGame.MMOPlayer")||!r.Readable(p,2736)||r.Get<unsigned>(p,2728)!=expected||r.Get<unsigned>(p,2732)!=0)return nullptr;return p;
}
inline std::wstring Snapshot(unsigned role,unsigned wireRune){
 owned_scene_provider::Registry r(image);if(!r.Refresh())return L"registry-unavailable";auto pass=r.BeginReadPass();auto* p=OwnPawn(r,role);if(!p)return L"own-pawn-unavailable";
 int weaponType=-1;auto* manager=r.Get<void*>(p,0x99c);auto* slots=r.Get<void*>(manager,0xa0);auto* weapon=r.Get<void*>(slots);auto* base=r.Get<void*>(weapon,0x258);
 if(!weapon)weaponType=0;else if(r.Readable(base,0x73))weaponType=r.Get<unsigned char>(base,0x71);
 std::wostringstream s;s<<L"request="<<Int(r,p,L"mmogame.mmoactor.currentrequestabilityid")<<L" serial="<<Int(r,p,L"mmogame.mmoactor.currentrequestabilityserialid")<<L" state="<<Byte(r,p,L"mmogame.mmoactor.currentabilitystate")<<L" weapon="<<weaponType<<L" attitude="<<Byte(r,p,L"mmogame.mmoactor.attitudetype")<<L" lastAttitude="<<Byte(r,p,L"mmogame.mmoactor.attitudetypelast")<<L" male="<<Bool(r,p,L"mmogame.mmoplayer.ismale")<<L" playing="<<Name(r,p,L"mmogame.mmoactor.playinganim")<<L" model="<<Int(r,p,L"mmogame.mmoactor.currentmodeltypeidx");
 auto a=Find(L"mmogame.mmoactor.abilities"),common=Find(L"mmogame.mmoability.spellcommonattribute");
 if(a.offset>=0&&a.size==16&&common.offset>=0&&common.size>=28&&r.Readable(static_cast<unsigned char*>(p)+a.offset,16)){
  auto* list=r.Get<void**>(p,a.offset);int count=r.Get<int>(p,a.offset+8),cap=r.Get<int>(p,a.offset+12);unsigned found=0;
  if(count>=0&&count<=512&&cap>=count&&cap<=4096&&r.Readable(list,size_t(count)*8))for(int i=0;i<count&&found<4;++i){auto* ability=list[i];if(!r.InstanceOfExact(ability,L"MMOGame.MMOAbility")||!r.Readable(static_cast<unsigned char*>(ability)+common.offset,28))continue;int id=r.Get<int>(ability,common.offset);if(id!=3201)continue;++found;s<<L" loadedAbility="<<r.Path(ability)<<L" id="<<id<<L" level="<<r.Get<int>(ability,common.offset+4)<<L" rune="<<r.Get<int>(ability,common.offset+24)<<L" selectedByWireRune="<<(r.Get<int>(ability,common.offset+24)==int(wireRune))<<L" clientFirst="<<Bool(r,ability,L"mmogame.mmoability.bclientplayfirst");}
 }
 return s.str();
}
inline uintptr_t __fastcall Prepare(void* self,const unsigned char* b,int size){
 unsigned role=0,spell=0,rune=0,serial=0,level=0;bool record=false;std::wstring before;
 if(self==image+0x315dcd0&&b&&size==25&&owned_canonical_roles::Memory(b,25)&&b[0]==95&&b[1]==0){
  memcpy(&role,b+2,4);spell=unsigned(b[6])|(unsigned(b[7])<<8);level=b[8];rune=b[9];serial=b[24];
  if((spell==3201||(spell>=32100&&spell<=32199))&&role==owned_scene_bridge::session.role&&owned_scene_bridge::session.thread==GetCurrentThreadId()&&Signature()){
   auto now=GetTickCount64(),previous=lastLog.load();if(now-previous>=1000&&lastLog.compare_exchange_strong(previous,now)){record=true;before=Snapshot(role,rune);}
  }
 }
 auto result=original(self,b,size);
 if(record&&output){auto after=Snapshot(role,rune);fprintf(output,"SorcererPrepare tick=%llu role=%u spell=%u level=%u rune=%u serial=%u weaponFactor=%u attackFactor=%u result=%llu before={%ls} after={%ls}; diagnostic-only, native invocation/result untouched\n",GetTickCount64(),role,spell,level,rune,serial,unsigned(b[20])|(unsigned(b[21])<<8),unsigned(b[22])|(unsigned(b[23])<<8),(unsigned long long)result,before.c_str(),after.c_str());fflush(output);}
 return result;
}
inline void Install(unsigned char* main,FILE* log){
 image=main;output=log;if(!main||!log||!Signature())return;static bool warmed=false;if(!warmed){WarmMetadata();warmed=metadataReady;}
 if(!metadataReady){fprintf(log,"SorcererPrepare diagnostic skipped: reflected metadata unavailable\n");fflush(log);return;}original=reinterpret_cast<Handler>(main+0xcce960);auto slot=reinterpret_cast<void* volatile*>(main+0x315dcd0+0x400+95*8);MEMORY_BASIC_INFORMATION region{};
 if(VirtualQuery(const_cast<void**>(slot),&region,sizeof(region))&&region.State==MEM_COMMIT&&(region.Protect&(PAGE_READWRITE|PAGE_WRITECOPY))&&!(region.Protect&(PAGE_GUARD|PAGE_NOACCESS))&&InterlockedCompareExchangePointer(slot,reinterpret_cast<void*>(Prepare),reinterpret_cast<void*>(original))==reinterpret_cast<void*>(original)){fprintf(log,"SorcererPrepare diagnostic armed exact writable opcode95; fields=%zu, own role only, <=1 line/sec; no code/player writes\n",fields.size());fflush(log);}
}
}




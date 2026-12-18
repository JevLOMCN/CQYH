#pragma once
// Independent candidate. Called only by the existing verified signed12 path.
// No engine/code hook and no entitlement/start/claim mutation.
#include "OwnedSceneBridge.h"
#include "PrivilegeExpirySnapshot.h"
#include <string>
#include <ctime>
namespace owned_privilege_expiry {
using Bytes=std::span<const unsigned char>;
using Registry=owned_scene_provider::Registry;
struct EngineString {wchar_t* data{};int count{},capacity{};};
static_assert(sizeof(EngineString)==16&&offsetof(EngineString,count)==8);
struct Cached {unsigned role{};std::uint64_t epoch{};privilege_expiry::View value{};ULONGLONG received{},lastScan{};void* ui{};int index{-1};std::wstring original,replacement;};
inline Cached cache;
inline void* fieldObject=nullptr;
inline bool Signature(unsigned char* image,size_t rva,std::initializer_list<unsigned char> bytes){return owned_canonical_roles::Memory(image+rva,bytes.size())&&!memcmp(image+rva,bytes.begin(),bytes.size());}
inline bool Signatures(unsigned char* image){
 return Signature(image,0xea4bf0,{0x40,0x55,0x53,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57,0x48,0x8d,0x6c,0x24,0xe1,0x48,0x81,0xec,0x98,0,0})&&
 Signature(image,0xea4d48,{0x48,0x8d,0x3d,0xb9,0x9f,0xab,0,0x41,0x83,0xbc,0x24,0xb0,1,0,0,0,0x74,0x0a,0x49,0x8b,0x94,0x24,0xa8,1})&&
 Signature(image,0x82150,{0x48,0x89,0x5c,0x24,8,0x57,0x48,0x83,0xec,0x20,0x8b,0xf9})&&
 Signature(image,0x821e0,{0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0xd9});
}
inline bool Text(Registry& r,void* ui,std::wstring& out){
 out.clear();if(!r.Readable(static_cast<unsigned char*>(ui)+0x1a8,16))return false;
 const auto s=r.Get<EngineString>(ui,0x1a8);
 if(s.count<1||s.count>256||s.capacity<s.count||s.capacity>4096||!r.Readable(s.data,size_t(s.count)*2)||s.data[s.count-1]!=0)return false;
 out.assign(s.data,size_t(s.count)-1);return out.find(L'\0')==std::wstring::npos;
}
inline bool Ui(Registry& r,unsigned char* image,void* ui){
 if(!r.Live(ui)||!r.Readable(ui,0x1e0)||r.Get<void*>(ui)!=image+0x1e96840||!r.InstanceOfExact(ui,L"MMOGame.MMOUIMonthlyCard"))return false;
 auto* movie=r.Get<void*>(ui,0xc0);return r.Live(movie)&&r.Get<void*>(ui,0x40)==movie;
}
inline bool Field(Registry& r){
 auto valid=[&](void* p){return r.Live(p)&&r.Path(p)==L"MMOGame.MMOUIMonthlyCard.UI_TEXT_EXPIRATIONDATE"&&r.ClassName(p)==L"StrProperty"&&r.Readable(p,0xa0)&&r.Get<int>(p,0x9c)==0x1a8&&r.Get<int>(p,0x7c)==16&&r.Get<int>(p,0x78)==1;};
 if(fieldObject&&valid(fieldObject))return true;fieldObject=nullptr;
 unsigned found=0;
 for(int i=0;i<r.count;++i){auto* p=r.Get<void*>(r.objects,size_t(i)*8);if(!r.Live(p)||r.ObjectName(p)!=L"UI_TEXT_EXPIRATIONDATE"||r.Path(p)!=L"MMOGame.MMOUIMonthlyCard.UI_TEXT_EXPIRATIONDATE")continue;
  if(!valid(p))return false;++found;fieldObject=p;
 }return found==1;
}
inline bool SetText(Registry& r,unsigned char* image,void* ui,const std::wstring& value){
 if(value.empty()||value.size()>255||value.find(L'\0')!=std::wstring::npos||!owned_canonical_roles::Memory(static_cast<unsigned char*>(ui)+0x1a8,16,true))return false;
 const auto old=r.Get<EngineString>(ui,0x1a8);std::wstring checked;if(!Text(r,ui,checked))return false;
 auto allocate=reinterpret_cast<void*(__fastcall*)(unsigned,unsigned)>(image+0x82150);
 auto release=reinterpret_cast<void(__fastcall*)(void*)>(image+0x821e0);
 auto* text=static_cast<wchar_t*>(allocate(unsigned((value.size()+1)*2),16));if(!text)return false;
 std::memcpy(text,value.c_str(),(value.size()+1)*2);
 EngineString next{text,int(value.size()+1),int(value.size()+1)};
 std::memcpy(static_cast<unsigned char*>(ui)+0x1a8,&next,16);release(old.data);return true;
}
inline bool Restore(Registry& r,unsigned char* image){
 if(!cache.ui)return true;
 std::wstring text;const bool live=Ui(r,image,cache.ui)&&r.Get<int>(cache.ui,0x38)==cache.index;
 bool ok=true;if(live&&Text(r,cache.ui,text)&&text==cache.replacement)ok=SetText(r,image,cache.ui,cache.original);
 if(ok){cache.ui=nullptr;cache.index=-1;cache.original.clear();cache.replacement.clear();}return ok;
}
inline bool Own(unsigned char* image){
 const auto& s=owned_scene_bridge::session;
 if(!s.thread||GetCurrentThreadId()!=s.thread||!s.role||!s.epoch||!s.provider||!s.adapter)return false;
 auto* c=owned_scene_provider::Read<void*>(image,0x3089c00+0x81c);auto* p=owned_scene_provider::Read<void*>(c,584);
 return owned_canonical_roles::Memory(p,2732)&&owned_scene_provider::Read<unsigned>(p,2728)==s.role;
}
inline bool Refresh(unsigned char* image,bool force=false){
 if(!cache.role&&!cache.ui)return true;
 const auto& s=owned_scene_bridge::session;if(!image||image!=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr))||!owned_scene_bridge::Enabled()||!s.thread||GetCurrentThreadId()!=s.thread)return false;
 const auto ticks=GetTickCount64();if(!force&&ticks-cache.lastScan<1000)return true;cache.lastScan=ticks;
 if(!Signatures(image)||!owned_role_bridge::ModuleIdentity(image,"084cece9319d45d5dcd9702c79d7c78dc922c0ade300c965ed1b32b5d058d26e","c0c1e4921f7f7a2e5bfcc83c10d2749717bdc6126433cd9ef3061a2dd98b84c5"))return false;
 Registry r(image);auto pass=r.BeginReadPass();if(!r.Refresh()||!Field(r))return false;
 const auto state=owned_scene_provider::Read<unsigned>(image,0x326c980);
 const bool active=Own(image)&&(state==3||state==4)&&cache.role==s.role&&cache.epoch==s.epoch&&cache.value.type==7&&
  std::uint64_t(cache.value.now)+(ticks-cache.received)/1000<cache.value.expire;
 if(!active)return Restore(r,image);
 void* ui=nullptr;
 if(cache.ui&&Ui(r,image,cache.ui)&&r.Get<int>(cache.ui,0x38)==cache.index)ui=cache.ui;
 else for(int i=0;i<r.count;++i){auto* p=r.Get<void*>(r.objects,size_t(i)*8);if(!Ui(r,image,p))continue;if(ui)return false;ui=p;}
 if(!ui)return false;
 if(cache.ui&&cache.ui!=ui&&!Restore(r,image))return false;
 if(!cache.ui){std::wstring text;if(!Text(r,ui,text)||text.find(L'%')==std::wstring::npos)return false;cache.original=text;cache.ui=ui;cache.index=r.Get<int>(ui,0x38);}
 std::time_t expiry=cache.value.expire;std::tm local{};wchar_t buffer[80]{};
 if(localtime_s(&local,&expiry)!=0||!std::wcsftime(buffer,80,L"有效期至 %Y-%m-%d %H:%M:%S",&local))return false;
 std::wstring replacement=buffer;if(replacement.find(L'%')!=std::wstring::npos)return false;
 std::wstring current;if(!Text(r,ui,current))return false;if(current==replacement){cache.replacement=replacement;return true;}
 if(current!=cache.original&&current!=cache.replacement)return false;
 if(!SetText(r,image,ui,replacement))return false;cache.replacement=replacement;
 // Exact native date formatter/update method. Original GFx payload and claim state remain native.
 reinterpret_cast<void(__fastcall*)(void*)>(image+0xea4bf0)(ui);return true;
}
inline bool Handle(unsigned char* image,void* self,Bytes clear,FILE* log){
 if(clear.size()<8||memcmp(clear.data(),"OWNPRIV1",8))return false;
 const auto& s=owned_scene_bridge::session;privilege_expiry::View v;
 auto u16=[&](size_t n){return unsigned(clear[n])|(unsigned(clear[n+1])<<8);};std::uint64_t epoch{};
 bool ok=clear.size()==48;
 if(ok){std::memcpy(&epoch,clear.data()+16,8);ok=u16(8)==752&&u16(10)==24&&privilege_expiry::U32(clear,12)==s.role&&epoch==s.epoch&&
  privilege_expiry::Parse(clear.subspan(24),v)&&v.role==s.role;}
 if(!ok||!image||image!=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr))||self!=image+0x315dcd0||!Own(image)||
    (cache.role==s.role&&cache.epoch==s.epoch&&v.now<cache.value.now)){if(log){fprintf(log,"Privilege expiry rejected: own role/epoch/body/thread or stale snapshot\n");fflush(log);}return true;}
 // Any role transition must restore the previous live instance before replacement.
 if(cache.role&&(cache.role!=s.role||cache.epoch!=s.epoch)){Refresh(image,true);if(cache.ui)return true;}
 cache.role=s.role;cache.epoch=s.epoch;cache.value=v;cache.received=GetTickCount64();const bool applied=Refresh(image,true);
 if(log){fprintf(log,"Privilege expiry authority role=%u epoch=%llu type=%u expire=%u dateApplied=%d\n",s.role,static_cast<unsigned long long>(s.epoch),v.type,v.expire,applied);fflush(log);}return true;
}
// Invoke on the owning game thread immediately BEFORE the existing saved-return
// callback clears its Session; never dereference an unregistered/destroyed UI.
inline bool Retire(unsigned char* image){
 if(!cache.role&&!cache.ui)return true;
 const auto& s=owned_scene_bridge::session;if(!image||!s.thread||GetCurrentThreadId()!=s.thread||!Signatures(image)||
  !owned_role_bridge::ModuleIdentity(image,"084cece9319d45d5dcd9702c79d7c78dc922c0ade300c965ed1b32b5d058d26e","c0c1e4921f7f7a2e5bfcc83c10d2749717bdc6126433cd9ef3061a2dd98b84c5"))return false;
 Registry r(image);auto pass=r.BeginReadPass();if(!r.Refresh()||!Field(r)||!Restore(r,image))return false;cache=Cached{};return true;
}
}

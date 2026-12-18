#pragma once
#include "OwnedCanonicalRoles.h"
#include "EmptyRoleUiBridge.h"
#include "OwnedF12Entry.h"
#include "OwnedMallDefault.h"
#include <bcrypt.h>
#include <cstdio>
#include <atomic>
#pragma comment(lib,"bcrypt.lib")

// An explicit, per-launch OWNED protocol adapter. No third-party VM payload is
// guessed: the bridge signs the actual current C++ role packet in OWNROLE1.
namespace owned_role_bridge {
inline std::string Hash(const unsigned char* data,size_t size){
 BCRYPT_ALG_HANDLE alg=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;DWORD objectSize=0,got=0;unsigned char digest[32]{};
 if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return {};
 std::string result;
 if(BCryptGetProperty(alg,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&objectSize),4,&got,0)>=0){
  std::vector<unsigned char> object(objectSize);
  if(BCryptCreateHash(alg,&hash,object.data(),objectSize,nullptr,0,0)>=0){
   if(size<=0xffffffffu&&BCryptHashData(hash,const_cast<PUCHAR>(data),static_cast<ULONG>(size),0)>=0&&BCryptFinishHash(hash,digest,32,0)>=0){
    const char* hex="0123456789abcdef";for(auto b:digest){result+=hex[b>>4];result+=hex[b&15];}
   }BCryptDestroyHash(hash);
  }
 }BCryptCloseAlgorithmProvider(alg,0);return result;
}
inline bool ModuleIdentity(unsigned char* image,std::string_view diskExpected,std::string_view codeExpected){
 static int cached=0;if(cached)return cached==1;
 cached=-1;wchar_t path[32768]{};
 if(!GetModuleFileNameW(nullptr,path,32768)||_wcsicmp(path,owned_canonical_roles::ClientFile(L"Binaries\\Win64\\MMOGame-Win64-Shipping.exe").c_str()))return false;
 HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(file==INVALID_HANDLE_VALUE)return false;LARGE_INTEGER size{};DWORD got=0;
 if(!GetFileSizeEx(file,&size)||size.QuadPart!=46395768){CloseHandle(file);return false;}
 std::vector<unsigned char> bytes(static_cast<size_t>(size.QuadPart));
 bool read=ReadFile(file,bytes.data(),static_cast<DWORD>(bytes.size()),&got,nullptr)&&got==bytes.size();CloseHandle(file);
 if(!read||Hash(bytes.data(),bytes.size())!=diskExpected)return false;
 if(!owned_canonical_roles::Memory(image+0x1000,26407372)||!owned_mall_default::MatchesCodeHash(Hash(image+0x1000,26407372),codeExpected))return false;
 cached=1;return true;
}
inline bool Metadata(unsigned char* image,std::span<const owned_canonical_roles::Field> fields,FILE* log,bool savedScene=false){
 auto& m=empty_ui::SharedMetadata(image);std::vector<empty_ui::Metadata::RoleField> requested;requested.reserve(fields.size());
 for(const auto& f:fields)requested.push_back({f.path,f.offset,f.size,f.dimension});
 const auto started=GetTickCount64();auto valid=m.Validate(log,requested,true,savedScene);
 if(log){fprintf(log,"TIMING metadata validation elapsed-ms=%llu valid=%d\n",GetTickCount64()-started,valid);fflush(log);}return valid;
}
inline bool Decode(const unsigned char* frame,int size,std::vector<unsigned char>& clear){
 if(!frame||size<132||size>4096||(size-4)%128||!empty_ui::Readable(frame,size)||(frame[2]|frame[3]<<8)!=size)return false;
 wchar_t text[2048]{};DWORD derSize=0;auto n=GetEnvironmentVariableW(L"CQYH_SWVEN_NETWORK_PUBLIC_DER",text,2048);
 if(!n||n>=2048||!CryptStringToBinaryW(text,n,CRYPT_STRING_BASE64,nullptr,&derSize,nullptr,nullptr)||derSize>512)return false;
 std::vector<unsigned char> der(derSize);if(!CryptStringToBinaryW(text,n,CRYPT_STRING_BASE64,der.data(),&derSize,nullptr,nullptr))return false;
 auto crypto=GetModuleHandleW(L"libcrypto-1_1-x64.dll");if(!crypto)return false;
 auto import=reinterpret_cast<void*(__cdecl*)(void**,const unsigned char**,long)>(GetProcAddress(crypto,"d2i_RSAPublicKey"));
 auto verify=reinterpret_cast<int(__cdecl*)(int,const unsigned char*,unsigned char*,void*,int)>(GetProcAddress(crypto,"RSA_public_decrypt"));
 auto release=reinterpret_cast<void(__cdecl*)(void*)>(GetProcAddress(crypto,"RSA_free"));if(!import||!verify||!release)return false;
 const unsigned char* cursor=der.data();auto rsa=import(nullptr,&cursor,static_cast<long>(der.size()));if(!rsa)return false;bool valid=cursor==der.data()+der.size();
 for(int at=4;at<size&&valid;at+=128){unsigned char block[128]{};int bytes=verify(128,frame+at,block,rsa,1);
  if(bytes<1||bytes>117||(at+128<size&&bytes!=117))valid=false;else clear.insert(clear.end(),block,block+bytes);
  SecureZeroMemory(block,sizeof(block));
 }release(rsa);if(!valid){SecureZeroMemory(clear.data(),clear.size());clear.clear();}return valid;
}
inline bool UiReady(unsigned char* image,FILE* log){
 const unsigned char sig[]={0x48,0x83,0xec,0x28,0x48,0x8b,0x0d,0x5d,0xb6,0x17,0x02,0x48,0x85,0xc9,0x75,0x1f};
 if(!empty_ui::Readable(image+0x10f0210,16)||memcmp(image+0x10f0210,sig,16))return false;
 if(!Metadata(image,owned_canonical_roles::kMetadata,log))return false;
 return empty_ui::SharedMetadata(image).PanelReady();
}
inline std::atomic<bool> returnPending{false};
inline std::uint64_t savedReturnGeneration=0,returnedListGeneration=0;
inline bool ValidReturnList(owned_canonical_roles::Bytes body){
 using namespace owned_canonical_roles;
 if(body.size()!=849||U16(body,0)!=1004||body[2]>8)return false;
 std::unordered_set<uint32_t> ids;int active=0,deleted=0;std::string why;
 for(size_t i=0;i<body[2];++i){ParsedRole r;if(!Parse94(body.subspan(3+i*94,94),r,why)||!ids.insert(r.value.id).second)return false;(r.value.deleteTime?deleted:active)++;}
 for(size_t i=3+body[2]*94;i<body.size();++i)if(body[i])return false;
 return active<=4&&deleted<=4;
}
inline bool Handle(unsigned short opcode,void* self,const unsigned char* frame,int size,FILE* log){
 wchar_t mode[2]{};if(!GetEnvironmentVariableW(L"CQYH_SWVEN_CANONICAL_ROLE_ADAPTER",mode,2)||mode[0]!=L'1')return false;
 // Own mode is fail-closed: a failed signature is NEVER sent to another parser.
 std::vector<unsigned char> clear;
 if(!Decode(frame,size,clear)||clear.size()<12||memcmp(clear.data(),"OWNROLE1",8)||owned_canonical_roles::U16(clear,8)!=opcode||owned_canonical_roles::U16(clear,10)!=clear.size()-12){fprintf(log,"Canonical role rejected: signed envelope boundary\n");fflush(log);return true;}
 auto body=std::span<const unsigned char>(clear).subspan(12);
 const bool savedList=opcode==1004&&returnPending&&ValidReturnList(body);
 if(body.size()<2||owned_canonical_roles::U16(body,0)!=opcode){fprintf(log,"Canonical role rejected: operation mismatch\n");fflush(log);return true;}
 auto image=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
 static DWORD messageThread=0;if(!messageThread)messageThread=GetCurrentThreadId();
 if(opcode>=1006&&opcode<=1009 || (opcode==1004&&returnPending&&empty_ui::Field<unsigned>(image,0x326c980)==3)){
  if(GetCurrentThreadId()!=messageThread||self!=image+0x315dcd0||
    !ModuleIdentity(image,"084cece9319d45d5dcd9702c79d7c78dc922c0ade300c965ed1b32b5d058d26e","c0c1e4921f7f7a2e5bfcc83c10d2749717bdc6126433cd9ef3061a2dd98b84c5")||
    (opcode!=1009&&!Metadata(image,owned_canonical_roles::kMetadata,log,savedList))){
   fprintf(log,"Role lifecycle rejected: module/metadata/thread boundary\n");fflush(log);return true;
  }
  if(opcode==1009){
   if(returnPending){fprintf(log,"Duplicate authoritative return ignored while awaiting actual saved list\n");fflush(log);return true;}
   if(body.size()!=2){fprintf(log,"Role return rejected: length\n");return true;}
   const unsigned state=empty_ui::Field<unsigned>(image,0x326c980);
   if(state!=3&&state!=4){fprintf(log,"Role return rejected: native state=%u\n",state);return true;}
   // This exact native handler returns from InGame. Login-only role-array
   // metadata is inapplicable until it has completed native scene cleanup.
   reinterpret_cast<uintptr_t(__fastcall*)(void*,const unsigned char*,int)>(image+0xceb5e0)(self,body.data(),2);
   ++savedReturnGeneration;returnPending=true;fprintf(log,"Authoritative save-complete return applied; awaiting real role list state=%u\n",empty_ui::Field<unsigned>(image,0x326c980));fflush(log);return true;
  }
  if(opcode>=1006&&opcode<=1008){
   if(body.size()!=6||!owned_canonical_roles::U32(body,2)||owned_canonical_roles::U32(body,2)>=0x10000000u||empty_ui::Field<unsigned>(image,0x326c980)!=2){fprintf(log,"Role lifecycle rejected: length/identity/state\n");return true;}
   const size_t handlers[]={0xcee0f0,0xcee340,0xcee4c0};
   reinterpret_cast<uintptr_t(__fastcall*)(void*,const unsigned char*,int)>(image+handlers[opcode-1006])(self,body.data(),6);
   fprintf(log,"Authoritative role lifecycle original applied opcode=%u\n",opcode);fflush(log);return true;
  }
  if(!ValidReturnList(body)){fprintf(log,"Return role list rejected before transition\n");return true;}
  // Commit verified real roles before requesting Selecting UI, so no stale list is shown.
 }
 if(opcode!=1004&&opcode!=1005){fprintf(log,"Canonical role rejected: unsupported operation\n");return true;}
 owned_canonical_roles::Boundary b;b.imageBase=reinterpret_cast<uintptr_t>(image);b.gameThreadId=messageThread;b.authoritativeSavedReturn=returnPending&&opcode==1004;
 b.isCurrentOwnedDiagnosticSession=[](){wchar_t value[2]{};return GetEnvironmentVariableW(L"CQYH_SWVEN_CANONICAL_ROLE_ADAPTER",value,2)&&value[0]==L'1';};
 b.isCreateUiReady=[&](){return UiReady(image,log);};
 b.currentState=[&](){return empty_ui::Field<unsigned>(image,0x326c980);};
 b.attestModule=[&](auto disk,auto code){auto started=GetTickCount64();auto valid=ModuleIdentity(image,disk,code);if(log){fprintf(log,"TIMING module identity elapsed-ms=%llu valid=%d\n",GetTickCount64()-started,valid);fflush(log);}return valid;};
 b.attestCurrentMetadata=[&](auto fields){return Metadata(image,fields,log,savedList);};
 b.verifyBackendProof=[&](auto kind,auto exact,auto){return (opcode==1004)==(kind==owned_canonical_roles::Kind::List)&&exact.size()==body.size()&&memcmp(exact.data(),body.data(),body.size())==0;};
 const auto applyStarted=GetTickCount64();owned_canonical_roles::Adapter adapter(std::move(b));auto result=opcode==1004?adapter.ApplyList(body):adapter.ApplyCreate(body);
 if(log){fprintf(log,"TIMING canonical apply elapsed-ms=%llu\n",GetTickCount64()-applyStarted);fflush(log);}
 fprintf(log,"Canonical backend role result: operation=%u code=%d reason=%s\n",opcode,int(result.code),result.reason.c_str());fflush(log);
 if(opcode==1004&&result.code!=owned_canonical_roles::Code::Rejected&&!owned_f12::Apply(image,log)){fprintf(log,"F12 new panel binding rejected: reflection/name boundary; original retained\n");fflush(log);}
 if(opcode==1005&&result.code!=owned_canonical_roles::Code::Rejected){
  // Complete ONLY the actual acknowledged Create request. Current SendCreate
  // checks handler.Array<bool>@148 slot1; never clear unrelated request locks.
  const unsigned char sig[]={0x48,0x8b,0x81,0x48,0x01,0,0,0x41,0x8b,0xe9,0x41,0x8b,0xf0,0x83,0x78,0x04};
  if(self==image+0x315dcd0&&empty_ui::Readable(image+0xceb488,16)&&!memcmp(image+0xceb488,sig,16)){
   auto flags=empty_ui::Field<int*>(self,0x148);int count=empty_ui::Field<int>(self,0x150);
   if(count>=2&&count<=64&&owned_canonical_roles::Memory(flags,size_t(count)*4,true))flags[1]=0;
  }
 }
 // Saved return already called native ReturnLogin, which owns its async map load.
 // Only initial Login1 needs the explicit Selecting request; never interrupt Loading3.
 if(result.code==owned_canonical_roles::Code::Applied&&opcode==1004&&empty_ui::Field<unsigned>(image,0x326c980)==1){
  const unsigned char sig[]={0x40,0x53,0x48,0x83,0xec,0x30,0x3b,0x0d,0x44,0x54,0x14,0x02,0x8b,0xd9,0x48,0xc7};
  if(empty_ui::Readable(image+0x1127530,sizeof(sig))&&!memcmp(image+0x1127530,sig,sizeof(sig))){
   auto started=GetTickCount64();reinterpret_cast<void(__fastcall*)(int)>(image+0x1127530)(2);
   if(log){fprintf(log,"TIMING selecting transition elapsed-ms=%llu\n",GetTickCount64()-started);fflush(log);}
  }
 }
 if(opcode==1004&&result.code!=owned_canonical_roles::Code::Rejected){
  if(savedList){returnedListGeneration=savedReturnGeneration;
   fprintf(log,"Saved-return real list committed while native-state=%u; await original ReturnLogin scene completion, no forced Selecting\n",empty_ui::Field<unsigned>(image,0x326c980));fflush(log);
  }
  returnPending=false;
  fprintf(log,"Authoritative return role list committed generation=%llu; native ResetData completed\n",static_cast<unsigned long long>(returnedListGeneration));fflush(log);
 }
 SecureZeroMemory(clear.data(),clear.size());return true;
}
}


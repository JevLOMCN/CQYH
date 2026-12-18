#pragma once
#include "OwnedCanonicalRoles.h"
#include <cstdio>
namespace owned_logo_probe {
using owned_canonical_roles::Memory;
template<class T> inline T Read(const void* p,unsigned n=0){T v{};auto* at=static_cast<const unsigned char*>(p)+n;if(Memory(at,sizeof(T)))std::memcpy(&v,at,sizeof(T));return v;}
inline std::wstring Wide(const wchar_t* p,unsigned cap){std::wstring s;for(unsigned i=0;p&&i<cap;i++){if(!Memory(p+i,2))return {};auto c=Read<wchar_t>(p+i);if(!c)return s;s+=c;}return {};}
inline std::wstring FStringAt(const void* p){auto* a=Read<wchar_t*>(p);int n=Read<int>(p,8),cap=Read<int>(p,12);if(n<1||n>1024||cap<n||cap>4096||!Memory(a,std::size_t(n)*2))return {};auto s=Wide(a,n);return s.size()+1==std::size_t(n)?s:std::wstring{};}
// Read only; parent must already attest exact Shipping SHA/current owned session.
// No Bink calls, no bypass of callbacks, and no allocation in target UE memory.
inline bool Snapshot(unsigned char* image,FILE* log){
 if(!image||image!=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr))||!log)return false;
 const unsigned char constructorSig[]={0x48,0x8d,0x05,0x16,0x75,0x7e,0x01,0x48,0x89,0x03};
 if(!Memory(image+0x1dba93,sizeof(constructorSig))||std::memcmp(image+0x1dba93,constructorSig,sizeof(constructorSig)))return false;
 auto path=Wide(reinterpret_cast<wchar_t*>(image+0x25a74a0),2048);
 auto* movie=Read<unsigned char*>(image,0x3088730);
 fprintf(log,"LogoProbe GEngineIni=%ls movie=%p\n",path.c_str(),movie);
 if(!Memory(movie,8)){fflush(log);return false;}
 auto* vt=Read<unsigned char*>(movie);fprintf(log,"LogoProbe movieVtableRva=%llx expectedBink=19c2fb0\n",static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(vt)-reinterpret_cast<std::uintptr_t>(image)));
 if(vt!=image+0x19c2fb0||!Memory(movie,0x140)){fflush(log);return false;}
 auto* data=Read<unsigned char*>(movie,0xc0);int n=Read<int>(movie,0xc8),cap=Read<int>(movie,0xcc);
 fprintf(log,"LogoProbe nativeStartupMovies count=%d capacity=%d step=%d\n",n,cap,Read<int>(movie,0xd0));
 if(n<0||n>64||cap<n||cap>1024||(!data&&n)|| (n&&!Memory(data,std::size_t(n)*0x34))){fflush(log);return false;}
 for(int i=0;i<n;i++){auto* entry=data+std::size_t(i)*0x34;auto moviePath=FStringAt(entry),name=FStringAt(entry+0x10);auto* buffer=Read<unsigned char*>(entry,0x20);unsigned size=Read<unsigned>(entry,0x28);unsigned char head[4]{};if(buffer&&size>=4&&Memory(buffer,4))std::memcpy(head,buffer,4);
  fprintf(log,"LogoProbe entry=%d path=%ls name=%ls buffer=%p bytes=%u first4=%02x%02x%02x%02x\n",i,moviePath.c_str(),name.c_str(),buffer,size,head[0],head[1],head[2],head[3]);
 }
 fflush(log);return true;
}
}


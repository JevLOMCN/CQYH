#pragma once
#include "OwnedCanonicalRoles.h"
#include <detours.h>
#include <cstdio>
#include <mutex>
#include <atomic>
#include <algorithm>
#include "LogoCpuPresent.h"
namespace owned_bink_observer {
using owned_canonical_roles::Memory;
// Actual x64 binkw64.dll exports undecorated BinkOpen RVA19C60 and
// BinkGetError RVA14B80. Windows x64 has a unified ABI; flags is U32, not size_t.
using OpenFn=void*(__cdecl*)(const char*,std::uint32_t);
using ErrorFn=char*(__cdecl*)();
inline OpenFn original=nullptr;inline ErrorFn getError=nullptr;
inline FILE* log=nullptr;inline std::mutex mutex;inline std::atomic<unsigned> sequence{0};
inline std::string Bounded(const char* p,unsigned max){std::string s;for(unsigned i=0;p&&i<max;++i){if(!Memory(p+i,1))return "<unreadable>";char c=p[i];if(!c)return s;s.push_back(c);}return s+"<bounded>";}
inline void* __cdecl Observe(const char* name,std::uint32_t flags){
 const auto incomingError=GetLastError();unsigned char h[4]{};bool isMemory=(flags&0x04000000u)!=0;
 bool readableHead=isMemory&&Memory(name,4);if(readableHead)std::memcpy(h,name,4);
 bool logo=false;if(!isMemory){auto path=Bounded(name,2048);std::transform(path.begin(),path.end(),path.begin(),[](unsigned char c){return char(c>='A'&&c<='Z'?c+32:c);});logo=path.find("logo")!=std::string::npos;}
 auto id=++sequence;SetLastError(incomingError);
 // Do not hold observer mutex across the original codec call.
 void* result=original(name,flags);const auto outgoingError=GetLastError();
 std::string error;if(!result&&getError)error=Bounded(getError(),512);
 if(id<=64&&log){std::lock_guard lock(mutex);
  fprintf(log,"BinkOpenObserve id=%u tick=%llu thread=%lu flags=%08x memory=%d pathContainsLogo=%d headReadable=%d head4=%02x%02x%02x%02x result=%p error=%s\n",id,static_cast<unsigned long long>(GetTickCount64()),GetCurrentThreadId(),flags,isMemory,logo,readableHead,h[0],h[1],h[2],h[3],result,error.c_str());
  // No HBINK field reads: returned handle layout is not needed to identify
  // encrypted input versus valid BIKi versus decoder/render failures.
  fflush(log);
 }
 if(result)logo_cpu_present::Opened(result,name,flags);
 SetLastError(outgoingError);return result;
}
// Call BEFORE native movie initialization. This does not LoadLibrary a codec,
// create a thread, start the game, change a flag, or replace any movie data.
inline bool Resolve(FILE* sink){
 auto dll=GetModuleHandleW(L"binkw64.dll");if(!dll)return false;
 original=reinterpret_cast<OpenFn>(GetProcAddress(dll,"BinkOpen"));
 getError=reinterpret_cast<ErrorFn>(GetProcAddress(dll,"BinkGetError"));
 log=sink;logo_cpu_present::SetLog(sink);return original&&getError&&log;
}
// Caller owns transaction Begin/UpdateThread/Commit and checks ALL statuses.
// Failure must abort transaction; do not silently install a partial network set.
inline LONG AttachInsideTransaction(){return original?DetourAttach(reinterpret_cast<PVOID*>(&original),reinterpret_cast<PVOID>(&Observe)):ERROR_PROC_NOT_FOUND;}
}

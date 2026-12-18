#pragma once
#include "OwnedCanonicalRoles.h"
#include <detours.h>
#include <cstdio>
#include <mutex>
#include <atomic>
#include "LogoCpuPresent.h"
namespace owned_bink_pipeline {
using owned_canonical_roles::Memory;
using OneInt=std::int32_t(__cdecl*)(void*);using OneVoid=void(__cdecl*)(void*);
using TwoVoid=void(__cdecl*)(void*,void*);using PauseInt=std::int32_t(__cdecl*)(void*,std::int32_t);
inline OneInt doFrame=nullptr,wait=nullptr;inline OneVoid nextFrame=nullptr;
inline TwoVoid getInfo=nullptr,registerBuffers=nullptr;inline PauseInt pause=nullptr;
inline FILE* sink=nullptr;inline std::mutex mutex;
inline std::atomic<unsigned> nDo{0},nNext{0},nWait{0},nInfo{0},nRegister{0},nPause{0};
inline unsigned Frame(void* h){const auto error=GetLastError();unsigned f=0;if(Memory(h,16))std::memcpy(&f,static_cast<unsigned char*>(h)+12,4);SetLastError(error);return f;}
inline bool Sample(unsigned n){return n<=3 || (n&(n-1))==0;}
inline void Record(const char* kind,unsigned n,void* handle,unsigned before,int result,const void* other=nullptr){
 const auto err=GetLastError();if(sink&&Sample(n)){std::lock_guard lock(mutex);fprintf(sink,"BinkPipeline %s count=%u tick=%llu tid=%lu handle=%p frameBefore=%u frameAfter=%u result=%d buffers=%p\n",kind,n,static_cast<unsigned long long>(GetTickCount64()),GetCurrentThreadId(),handle,before,Frame(handle),result,other);if(other && Memory(other,216) && (!std::strcmp(kind,"GetFrameBuffersInfo")||!std::strcmp(kind,"RegisterFrameBuffers"))){
    const auto* bytes=static_cast<const unsigned char*>(other);std::uint32_t header[6]{};std::memcpy(header,bytes,24);
    fprintf(sink,"BinkPipeline FrameBuffers kind=%s total=%u width=%u height=%u chromaWidth=%u chromaHeight=%u bufferFrame=%u\n",kind,header[0],header[1],header[2],header[3],header[4],header[5]);
    if(header[0]<=2)for(unsigned f=0;f<header[0];++f)for(unsigned plane=0;plane<4;++plane){const auto* entry=bytes+24+(f*4+plane)*24;std::int32_t allocate=0;void* buffer=nullptr;std::uint32_t pitch=0;std::memcpy(&allocate,entry,4);std::memcpy(&buffer,entry+8,8);std::memcpy(&pitch,entry+16,4);fprintf(sink,"BinkPipeline Plane frame=%u plane=%u allocate=%d buffer=%p pitch=%u\n",f,plane,allocate,buffer,pitch);}
  }
  fflush(sink);}SetLastError(err);
}
inline std::int32_t __cdecl Do(void* h){auto f=Frame(h);auto r=doFrame(h);auto error=GetLastError();logo_cpu_present::Frame(h);SetLastError(error);Record("DoFrame",++nDo,h,f,r);return r;}
inline void __cdecl Next(void* h){auto f=Frame(h);nextFrame(h);Record("NextFrame",++nNext,h,f,0);}
inline std::int32_t __cdecl Wait(void* h){auto f=Frame(h);auto r=wait(h);Record("Wait",++nWait,h,f,r);return r;}
inline void __cdecl Info(void* h,void* p){auto f=Frame(h);getInfo(h,p);Record("GetFrameBuffersInfo",++nInfo,h,f,0,p);}
inline void __cdecl Register(void* h,void* p){auto f=Frame(h);registerBuffers(h,p);Record("RegisterFrameBuffers",++nRegister,h,f,0,p);}
inline std::int32_t __cdecl Pause(void* h,std::int32_t p){auto f=Frame(h);auto r=pause(h,p);Record(p?"Pause1":"Pause0",++nPause,h,f,r);return r;}
inline bool Resolve(FILE* file){auto m=GetModuleHandleW(L"binkw64.dll");if(!m||!file)return false;
 doFrame=reinterpret_cast<OneInt>(GetProcAddress(m,"BinkDoFrame"));nextFrame=reinterpret_cast<OneVoid>(GetProcAddress(m,"BinkNextFrame"));wait=reinterpret_cast<OneInt>(GetProcAddress(m,"BinkWait"));
 getInfo=reinterpret_cast<TwoVoid>(GetProcAddress(m,"BinkGetFrameBuffersInfo"));registerBuffers=reinterpret_cast<TwoVoid>(GetProcAddress(m,"BinkRegisterFrameBuffers"));pause=reinterpret_cast<PauseInt>(GetProcAddress(m,"BinkPause"));sink=file;
 return doFrame&&nextFrame&&wait&&getInfo&&registerBuffers&&pause;
}
// Caller owns full Detours transaction. Any failure => Abort, not partial commit.
inline LONG AttachInsideTransaction(){LONG r;
 if(!doFrame||!nextFrame||!wait||!getInfo||!registerBuffers||!pause)return ERROR_PROC_NOT_FOUND;
 if((r=DetourAttach(reinterpret_cast<PVOID*>(&doFrame),reinterpret_cast<PVOID>(&Do)))!=NO_ERROR)return r;
 if((r=DetourAttach(reinterpret_cast<PVOID*>(&nextFrame),reinterpret_cast<PVOID>(&Next)))!=NO_ERROR)return r;
 if((r=DetourAttach(reinterpret_cast<PVOID*>(&wait),reinterpret_cast<PVOID>(&Wait)))!=NO_ERROR)return r;
 if((r=DetourAttach(reinterpret_cast<PVOID*>(&getInfo),reinterpret_cast<PVOID>(&Info)))!=NO_ERROR)return r;
 if((r=DetourAttach(reinterpret_cast<PVOID*>(&registerBuffers),reinterpret_cast<PVOID>(&Register)))!=NO_ERROR)return r;
 if((r=DetourAttach(reinterpret_cast<PVOID*>(&pause),reinterpret_cast<PVOID>(&Pause)))!=NO_ERROR)return r;
 return NO_ERROR; // v2 owns a separate silent visual stream; native Close is untouched.
}
}


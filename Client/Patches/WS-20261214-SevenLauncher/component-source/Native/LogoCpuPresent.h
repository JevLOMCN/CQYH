#pragma once
// Optional presentation-only fallback for the exact currently decoded logo.
// Owns one separate silent CPU stream; never changes the original/native stream,
// its codec flags/buffers/returns, or UE scene state.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#include <array>
#include <vector>
#include <string>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <atomic>
#include "LoadingTransitionPolicy.h"
#pragma comment(lib,"bcrypt.lib")
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"gdi32.lib")
namespace logo_cpu_present {
inline constexpr std::size_t kBytes=3601372;
inline constexpr DWORD kWidth=1920,kHeight=1080,kFrames=92;
inline constexpr char kSha[]="b51183ec28d49b7f8aaef88375f5039f5ec454a55a00b2fc42045a0f4ae21366";
inline constexpr DWORD kFromMemory=0x04000000;
inline constexpr ULONGLONG kHardLimitMs=15000;
inline constexpr double kFrameSeconds=166833.0/5000000.0;
using CopyFn=int(__stdcall*)(void*,void*,int,unsigned,unsigned,unsigned,unsigned);
inline bool Enabled(){wchar_t v[3]{};return GetEnvironmentVariableW(L"CQYH_SWVEN_SOFTWARE_LOGO",v,3)==1&&v[0]==L'1';}
inline bool Readable(const void* p,std::size_t n){
 auto at=reinterpret_cast<std::uintptr_t>(p);if(!p||n>UINTPTR_MAX-at)return false;
 const auto end=at+n;while(at<end){MEMORY_BASIC_INFORMATION r{};
  if(!VirtualQuery(reinterpret_cast<void*>(at),&r,sizeof(r))||r.State!=MEM_COMMIT||(r.Protect&(PAGE_NOACCESS|PAGE_GUARD)))return false;
  auto base=reinterpret_cast<std::uintptr_t>(r.BaseAddress);if(r.RegionSize>UINTPTR_MAX-base)return false;
  auto next=base+r.RegionSize;if(next<=at)return false;at=(std::min)(end,next);
 }return true;
}
inline std::uint32_t U32(const void* p,std::size_t off){std::uint32_t v=0;if(Readable(static_cast<const unsigned char*>(p)+off,4))std::memcpy(&v,static_cast<const unsigned char*>(p)+off,4);return v;}
inline std::string Sha256(const void* bytes,std::size_t length){
 if(!bytes||length>0xffffffffu)return {};BCRYPT_ALG_HANDLE alg=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;
 DWORD size=0,got=0;std::string out;
 if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return {};
 if(BCryptGetProperty(alg,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&size),4,&got,0)>=0){
  std::vector<unsigned char> object(size);std::array<unsigned char,32> digest{};
  if(BCryptCreateHash(alg,&hash,object.data(),size,nullptr,0,0)>=0){
   if(BCryptHashData(hash,reinterpret_cast<PUCHAR>(const_cast<void*>(bytes)),ULONG(length),0)>=0&&BCryptFinishHash(hash,digest.data(),32,0)>=0){
    const char* hex="0123456789abcdef";for(auto b:digest){out+=hex[b>>4];out+=hex[b&15];}
   }BCryptDestroyHash(hash);
  }
 }BCryptCloseAlgorithmProvider(alg,0);return out;
}
inline bool ExactInput(const void* bytes,unsigned flags){
 return (flags&kFromMemory)&&Readable(bytes,44)&&U32(bytes,0)==0x694b4942&&U32(bytes,4)+std::uint64_t(8)==kBytes&&
  U32(bytes,8)==kFrames&&U32(bytes,20)==kWidth&&U32(bytes,24)==kHeight&&
  Readable(bytes,kBytes)&&Sha256(bytes,kBytes)==kSha;
}
// Fit without cropping or aspect distortion; centering leaves a black border.
inline RECT FitRect(int w,int h){
 if(w<=0||h<=0)return RECT{};
 const auto scaledWidth=(std::min<std::int64_t>)(w,std::int64_t(h)*kWidth/kHeight);
 const auto scaledHeight=scaledWidth*kHeight/kWidth;
 int x=(w-int(scaledWidth))/2,y=(h-int(scaledHeight))/2;
 return {x,y,x+int(scaledWidth),y+int(scaledHeight)};
}
// Hook owners must also test this BEFORE updating any native movie context.
// Every private-codec call is in this TLS scope, including Open/Close/Sound.
inline thread_local unsigned ownCodecDepth=0;
inline bool IsOwnDecoderCall()noexcept{return ownCodecDepth!=0;}
struct OwnCodecCall {OwnCodecCall(){++ownCodecDepth;}~OwnCodecCall(){--ownCodecDepth;}OwnCodecCall(const OwnCodecCall&)=delete;};
struct Api {
 using OpenFn=void*(__stdcall*)(const char*,unsigned);
 using FrameFn=int(__stdcall*)(void*);
 using VoidFn=void(__stdcall*)(void*);
 using SoundFn=int(__stdcall*)(void*,int);
 OpenFn open=nullptr;FrameFn decode=nullptr;VoidFn next=nullptr,close=nullptr;CopyFn copy=nullptr;SoundFn sound=nullptr;
 bool Resolve(){
  auto lib=GetModuleHandleW(L"binkw64.dll");if(!lib)return false;
  wchar_t root[32768]{},actual[32768]{},expected[32768]{};
  auto n=GetEnvironmentVariableW(L"CQYH_SWVEN_CLIENT_ROOT",root,32768);if(!n||n>=32768)return false;
  std::wstring path(root,n);while(!path.empty()&&(path.back()==L'\\'||path.back()==L'/'))path.pop_back();
  path+=L"\\Binaries\\Win64\\binkw64.dll";
  if(!GetFullPathNameW(path.c_str(),32768,expected,nullptr)||!GetModuleFileNameW(lib,actual,32768)||_wcsicmp(actual,expected))return false;
  open=reinterpret_cast<OpenFn>(GetProcAddress(lib,"BinkOpen"));decode=reinterpret_cast<FrameFn>(GetProcAddress(lib,"BinkDoFrame"));
  next=reinterpret_cast<VoidFn>(GetProcAddress(lib,"BinkNextFrame"));close=reinterpret_cast<VoidFn>(GetProcAddress(lib,"BinkClose"));
  copy=reinterpret_cast<CopyFn>(GetProcAddress(lib,"BinkCopyToBuffer"));sound=reinterpret_cast<SoundFn>(GetProcAddress(lib,"BinkSetSoundOnOff"));
  return open&&decode&&next&&close&&copy&&sound;
 }
};
struct State {
 SRWLOCK pixelsLock=SRWLOCK_INIT,lifecycleLock=SRWLOCK_INIT;
 std::vector<unsigned char> plaintext,pixels;
 bool hasFrame=false;
 unsigned publishedFrame=0;
 std::atomic<bool> transitioning{false};std::atomic<unsigned> transitionSeconds{0};
 std::atomic<bool> paintOk{false};std::atomic<unsigned> paintedFrame{0};
 Api api;
 void* nativeParent=nullptr;
 HANDLE stop=nullptr,thread=nullptr;DWORD threadId=0;
 HMODULE moduleRef=nullptr;
 ULONGLONG startedAt=0;
 std::atomic<FILE*> log{nullptr};
};
inline State& S(){static State* s=new State;return *s;}
inline void SetLog(FILE* file)noexcept{S().log.store(file,std::memory_order_release);}
inline void Log(const char* text){if(auto* f=S().log.load(std::memory_order_acquire)){fprintf(f,"Software logo v2 tick=%llu tid=%lu: %s\n",static_cast<unsigned long long>(GetTickCount64()),GetCurrentThreadId(),text);fflush(f);}}
struct Shared {SRWLOCK* p;explicit Shared(SRWLOCK& l):p(&l){AcquireSRWLockShared(p);}~Shared(){ReleaseSRWLockShared(p);}};
struct Exclusive {SRWLOCK* p;explicit Exclusive(SRWLOCK& l):p(&l){AcquireSRWLockExclusive(p);}~Exclusive(){ReleaseSRWLockExclusive(p);}};
inline bool SamePid(HWND h){DWORD pid=0;return h&&GetWindowThreadProcessId(h,&pid)&&pid==GetCurrentProcessId();}
// Actual current foreground game viewport may be owned by a stable root owner.
// Do not reject a Bink viewport solely for having GW_OWNER.
inline HWND ForegroundViewport(HWND overlay=nullptr){
 auto h=GetForegroundWindow();RECT r{};wchar_t klass[128]{};
 if(!SamePid(h)||h==overlay||!IsWindowVisible(h)||IsIconic(h)||!GetClientRect(h,&r)||
    r.right-r.left<320||r.bottom-r.top<200||!GetClassNameW(h,klass,128)||
    !_wcsicmp(klass,L"#32770")||!_wcsicmp(klass,L"ConsoleWindowClass")||
    !_wcsicmp(klass,L"CQYH.OwnedLogo.CpuPresent.v2"))return nullptr;
 return h;
}
inline LRESULT CALLBACK WndProc(HWND h,UINT msg,WPARAM w,LPARAM l){
 struct BackBuffer { HDC dc=nullptr;HBITMAP bitmap=nullptr;HGDIOBJ previous=nullptr;int width=0,height=0;
  void Reset(){if(dc&&previous)SelectObject(dc,previous);if(bitmap)DeleteObject(bitmap);if(dc)DeleteDC(dc);dc=nullptr;bitmap=nullptr;previous=nullptr;width=height=0;}
 };
 static thread_local BackBuffer back;
 if(msg==WM_NCHITTEST)return HTTRANSPARENT;
 if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
 if(msg==WM_ERASEBKGND)return 1;
 if(msg==WM_DESTROY){back.Reset();PostQuitMessage(0);return 0;}
 if(msg==WM_PAINT){auto& s=S();s.paintOk.store(false);PAINTSTRUCT p{};HDC output=BeginPaint(h,&p);RECT r{};GetClientRect(h,&r);
  const int width=r.right-r.left,height=r.bottom-r.top;
  if(width<=0||height<=0){EndPaint(h,&p);return 0;}
  if(!back.dc||back.width!=width||back.height!=height){back.Reset();back.dc=CreateCompatibleDC(output);back.bitmap=CreateCompatibleBitmap(output,width,height);
   if(back.dc&&back.bitmap){back.previous=SelectObject(back.dc,back.bitmap);back.width=width;back.height=height;}}
  HDC dc=back.dc&&back.bitmap?back.dc:output;
  FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));bool drew=false;unsigned shownFrame=0;
  {Shared lock(s.pixelsLock);if(s.hasFrame&&s.pixels.size()==std::size_t(kWidth)*kHeight*4){
   BITMAPINFO b{};b.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);b.bmiHeader.biWidth=kWidth;b.bmiHeader.biHeight=-LONG(kHeight);
   b.bmiHeader.biPlanes=1;b.bmiHeader.biBitCount=32;b.bmiHeader.biCompression=BI_RGB;
   auto fit=FitRect(r.right-r.left,r.bottom-r.top);SetStretchBltMode(dc,HALFTONE);SetBrushOrgEx(dc,0,0,nullptr);
   auto rows=StretchDIBits(dc,fit.left,fit.top,fit.right-fit.left,fit.bottom-fit.top,0,0,kWidth,kHeight,s.pixels.data(),&b,DIB_RGB_COLORS,SRCCOPY);
   drew=rows>0;shownFrame=s.publishedFrame;
  }}
  if(s.transitioning.load()){
   RECT label{0,(std::max)(0,height-72),width,height};
   FillRect(dc,&label,static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
   wchar_t message[128]{};auto seconds=s.transitionSeconds.load();
   swprintf_s(message,L"\u6b63\u5728\u52a0\u8f7d\u5f00\u95e8\u573a\u666f%ls  %u\u79d2",seconds%3==0?L".":seconds%3==1?L"..":L"...",seconds);
   auto font=GetStockObject(DEFAULT_GUI_FONT);auto oldFont=SelectObject(dc,font);
   SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(235,220,174));
   DrawTextW(dc,message,-1,&label,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);SelectObject(dc,oldFont);
  }
  if(dc!=output)drew=(BitBlt(output,0,0,width,height,dc,0,0,SRCCOPY)!=FALSE)&&drew;
  s.paintOk.store(drew);if(drew)s.paintedFrame.store(shownFrame);EndPaint(h,&p);return 0;
 }
 return DefWindowProcW(h,msg,w,l);
}
inline bool Pump(HWND h,HANDLE stop,DWORD ms){
 MSG m{};while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){if(m.message==WM_QUIT)return false;TranslateMessage(&m);DispatchMessageW(&m);}
 return MsgWaitForMultipleObjects(1,&stop,FALSE,ms,QS_ALLINPUT)!=WAIT_OBJECT_0&&IsWindow(h);
}
inline bool PlaceOverForeground(HWND h,HWND target){
 if(!target||!SamePid(target)||target!=GetForegroundWindow())return false;
 RECT r{};POINT origin{};if(!GetClientRect(target,&r)||!ClientToScreen(target,&origin))return false;
 // Keep the display unowned: a short-lived native Bink viewport must not
 // destroy this window while its complete private playback is still running.
 // Topmost only while an eligible original game viewport is actually foreground.
 return SetWindowPos(h,HWND_TOPMOST,origin.x,origin.y,r.right-r.left,r.bottom-r.top,SWP_NOACTIVATE|SWP_SHOWWINDOW)!=FALSE;
}
inline void Hide(HWND h){ShowWindow(h,SW_HIDE);SetWindowPos(h,HWND_NOTOPMOST,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE);}
inline DWORD WINAPI WindowThread(void*){
 auto& s=S();const wchar_t* klass=L"CQYH.OwnedLogo.CpuPresent.v2";
 WNDCLASSEXW wc{};wc.cbSize=sizeof(wc);wc.lpfnWndProc=WndProc;wc.hInstance=s.moduleRef;wc.lpszClassName=klass;
 auto atom=RegisterClassExW(&wc);HWND h=nullptr;void* ownBink=nullptr;
 if(atom||GetLastError()==ERROR_CLASS_ALREADY_EXISTS)h=CreateWindowExW(
   WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,klass,L"",WS_POPUP,0,0,1,1,nullptr,nullptr,s.moduleRef,nullptr);
 if(h){
  std::vector<unsigned char> nextPixels(std::size_t(kWidth)*kHeight*4);
  LARGE_INTEGER frequency{},last{};QueryPerformanceFrequency(&frequency);QueryPerformanceCounter(&last);
  double visibleSeconds=0;unsigned frame=0;bool clockStarted=false,completed=false;RECT lastRect{};HWND lastTarget=nullptr;bool visible=false;
  loading_transition::Policy handoff;ULONGLONG transitionAt=0,lastProbe=0,lastLoadingPaint=0;bool handedOff=false;
  while(Enabled()&&WaitForSingleObject(s.stop,0)!=WAIT_OBJECT_0&&
    (completed?GetTickCount64()-transitionAt<60000:GetTickCount64()-s.startedAt<kHardLimitMs)){
   if(!Pump(h,s.stop,16))break;
   LARGE_INTEGER now{};QueryPerformanceCounter(&now);double delta=double(now.QuadPart-last.QuadPart)/double(frequency.QuadPart);last=now;
   auto target=ForegroundViewport(h);
   // Polling does not remove the original game's WM_KEY messages or change focus.
   if(SamePid(GetForegroundWindow())&&(GetAsyncKeyState(VK_ESCAPE)&0x8000))break;
   if(!target){if(completed)handoff.Observe(GetTickCount64(),0,false,false,0);Hide(h);visible=false;continue;} // Pause the owned playback clock while hidden.
   if(!ownBink){
    // Absolutely no SRW lock is held across hooked Bink calls. The host must
    // early-bypass its nativeCtx handling whenever IsOwnDecoderCall() is true.
    {OwnCodecCall scope;ownBink=s.api.open(reinterpret_cast<const char*>(s.plaintext.data()),kFromMemory);
     if(ownBink)s.api.sound(ownBink,0);}
    if(!ownBink||!Readable(ownBink,28)||U32(ownBink,0)!=kWidth||U32(ownBink,4)!=kHeight||U32(ownBink,8)!=kFrames)break;
    Log("private silent CPU stream opened after real foreground viewport ready");
    QueryPerformanceCounter(&last);delta=0;
   }
   if(clockStarted&&visible)visibleSeconds+=delta;
   if(!completed&&frame==kFrames&&s.paintedFrame.load()==kFrames&&visibleSeconds>=double(kFrames)*kFrameSeconds){
    completed=true;transitionAt=GetTickCount64();s.transitioning.store(true);s.transitionSeconds.store(0);
    Log("all92 frames painted; visible cadence completed; loading handoff started");
   }
   if(completed){
    auto tick=GetTickCount64();s.transitionSeconds.store(unsigned((tick-transitionAt)/1000));
    if(tick-lastProbe>=200){
     DWORD_PTR result=0;IO_COUNTERS io{};auto viewport=ForegroundViewport(h);
     bool ioValid=GetProcessIoCounters(GetCurrentProcess(),&io)!=FALSE;
     bool responsive=viewport&&SendMessageTimeoutW(viewport,WM_NULL,0,0,SMTO_ABORTIFHUNG|SMTO_BLOCK|SMTO_ERRORONEXIT,50,&result)!=0;
     lastProbe=tick;
     if(handoff.Observe(tick,reinterpret_cast<std::uintptr_t>(viewport),responsive,ioValid,io.ReadTransferCount)){
      handedOff=true;Log("loading handoff: viewport responsive and reads stable1500ms; revealing native scene");break;
     }
    }
   }
   bool published=false;
   if(frame==0||(frame<kFrames&&visibleSeconds>=double(frame)*kFrameSeconds)){
    int copied=-1;
    {OwnCodecCall scope;if(frame)s.api.next(ownBink);s.api.decode(ownBink);
     copied=s.api.copy(ownBink,nextPixels.data(),int(kWidth*4),kHeight,0,0,3);}
    if(copied!=0)break;
    // Publish pixels only. No native codec or HWND operation executes in this lock.
    {Exclusive lock(s.pixelsLock);s.pixels.swap(nextPixels);s.hasFrame=true;s.publishedFrame=frame+1;}
    ++frame;published=true;if(frame==45)Log("frame45 published; full private playback continues");
   }
   // A viewport transition is re-evaluated every loop; no cached HWND equality.
   target=ForegroundViewport(h);if(!target||!PlaceOverForeground(h,target)){Hide(h);visible=false;continue;}
   RECT currentRect{};GetWindowRect(h,&currentRect);
   const bool changed=!visible||lastTarget!=target||std::memcmp(&lastRect,&currentRect,sizeof(RECT));
   if(published||changed||(completed&&GetTickCount64()-lastLoadingPaint>=200)){
    InvalidateRect(h,nullptr,FALSE);UpdateWindow(h);if(completed)lastLoadingPaint=GetTickCount64();
   }
   visible=IsWindowVisible(h)&&s.paintOk.load();lastTarget=target;lastRect=currentRect;
   if(!clockStarted&&visible){clockStarted=true;visibleSeconds=0;QueryPerformanceCounter(&last);}
  }
  Hide(h);s.transitioning.store(false);
  Log(handedOff?"loading overlay closed after responsive handoff":completed?"loading overlay cancelled or reached60s bound; native game left intact":"overlay cancelled, hidden, paint failed, or bounded timeout");
 }
 // The private stream is UI-thread-owned and silent. Parent native Close is NOT
 // a cancellation signal: it may finish invisibly before this playback is visible.
 if(ownBink){OwnCodecCall scope;s.api.close(ownBink);}
 if(h&&IsWindow(h))DestroyWindow(h);if(atom)UnregisterClassW(klass,s.moduleRef);
 auto module=s.moduleRef;s.moduleRef=nullptr;FreeLibraryAndExitThread(module,0);return 0;
}
inline void Opened(void* handle,const void* input,unsigned flags)noexcept{
 if(IsOwnDecoderCall())return; // MUST precede all SRW acquisition/hash work.
 try{
  if(!Enabled()||!handle||!ExactInput(input,flags)||!Readable(handle,28)||
     U32(handle,0)!=kWidth||U32(handle,4)!=kHeight||U32(handle,8)!=kFrames)return;
  auto& s=S();Exclusive lifecycle(s.lifecycleLock);
  if(s.thread){if(WaitForSingleObject(s.thread,0)!=WAIT_OBJECT_0)return;CloseHandle(s.thread);s.thread=nullptr;}
  if(s.stop){CloseHandle(s.stop);s.stop=nullptr;}
  Api api;if(!api.Resolve())return;
  std::vector<unsigned char> saved(static_cast<const unsigned char*>(input),static_cast<const unsigned char*>(input)+kBytes);
  {Exclusive lock(s.pixelsLock);s.plaintext.swap(saved);s.pixels.assign(std::size_t(kWidth)*kHeight*4,0);s.hasFrame=false;s.publishedFrame=0;s.paintOk.store(false);s.paintedFrame.store(0);}
  s.transitioning.store(false);s.transitionSeconds.store(0);s.api=api;s.nativeParent=handle;s.startedAt=GetTickCount64();Log("exact logo accepted; waiting for real foreground viewport");
  HMODULE own=nullptr;if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,reinterpret_cast<LPCWSTR>(&WindowThread),&own))return;
  s.moduleRef=own;s.stop=CreateEventW(nullptr,TRUE,FALSE,nullptr);
  if(s.stop)s.thread=CreateThread(nullptr,0,WindowThread,nullptr,0,&s.threadId);
  if(!s.thread){if(s.stop){CloseHandle(s.stop);s.stop=nullptr;}s.moduleRef=nullptr;FreeLibrary(own);}
 }catch(...){ }
}
// Independent mode: parent decoded frames NEVER overwrite private displayed pixels.
inline void Frame(void*)noexcept{if(IsOwnDecoderCall())return;}
inline void Closing(void*)noexcept{if(IsOwnDecoderCall())return; /* Native close never truncates owned playback. */}
inline void Closed(void* h)noexcept{if(IsOwnDecoderCall())return;Closing(h);}
inline bool Shutdown(DWORD waitMs=1000)noexcept{
 if(IsOwnDecoderCall())return false;
 auto& s=S();Exclusive lifecycle(s.lifecycleLock);if(s.stop)SetEvent(s.stop);
 if(s.thread&&s.threadId==GetCurrentThreadId())return false;
 if(s.thread&&WaitForSingleObject(s.thread,waitMs)!=WAIT_OBJECT_0)return false;
 if(s.thread){CloseHandle(s.thread);s.thread=nullptr;}if(s.stop){CloseHandle(s.stop);s.stop=nullptr;}
 {Exclusive lock(s.pixelsLock);s.plaintext.clear();s.pixels.clear();s.hasFrame=false;}s.nativeParent=nullptr;return true;
}
} // namespace logo_cpu_present

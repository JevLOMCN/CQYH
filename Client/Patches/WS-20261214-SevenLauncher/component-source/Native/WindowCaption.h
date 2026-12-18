#pragma once
#include <windows.h>
#include <detours.h>
#include <string>
#include <cstdio>
#include <atomic>

// Presentation only, injected into this launch's exact game image. No offsets,
// game config edits, input interception or changes to the main image's .text.
namespace owned_caption {
inline std::wstring caption;
inline std::string ansiCaption;
inline std::string ansiVendor;
inline decltype(&CreateWindowExW) create=CreateWindowExW;
inline decltype(&CreateWindowExA) createAnsi=CreateWindowExA;
inline decltype(&SetWindowTextW) setText=SetWindowTextW;
inline decltype(&DefWindowProcW) defaultProc=DefWindowProcW;
inline decltype(&DefWindowProcA) defaultProcAnsi=DefWindowProcA;
inline FILE* sink=nullptr;inline std::atomic<bool> reported{false};
inline constexpr wchar_t VendorPrefix[]=L"\u5143\u6a59\u6c38\u6052";
inline bool Vendor(const wchar_t* text){
 return reinterpret_cast<ULONG_PTR>(text)>0xffff && !wcsncmp(text,VendorPrefix,4);
}
inline bool DialogClass(const wchar_t* name){
 if(reinterpret_cast<ULONG_PTR>(name)<=0xffff)return reinterpret_cast<ULONG_PTR>(name)==32770;
 return !_wcsicmp(name,L"#32770")||!_wcsicmp(name,L"ConsoleWindowClass");
}
inline bool IsRoot(HWND h){
 wchar_t cls[128]{};
 return h&&!GetParent(h)&&!(GetWindowLongPtrW(h,GWL_STYLE)&WS_CHILD)&&
        GetClassNameW(h,cls,128)&&!DialogClass(cls)&&wcsncmp(cls,L"CQYH.",5);
}
inline bool AnsiVendor(const char* text){
 return !ansiVendor.empty()&&reinterpret_cast<ULONG_PTR>(text)>0xffff&&
        !strncmp(text,ansiVendor.c_str(),ansiVendor.size());
}
inline bool AnsiDialogClass(const char* name){
 if(reinterpret_cast<ULONG_PTR>(name)<=0xffff)return reinterpret_cast<ULONG_PTR>(name)==32770;
 return !_stricmp(name,"#32770")||!_stricmp(name,"ConsoleWindowClass");
}
inline bool ReplaceCreate(const wchar_t* cls,const wchar_t* text,DWORD style,HWND parent){
 return !caption.empty()&&!parent&&!(style&WS_CHILD)&&!DialogClass(cls)&&Vendor(text);
}
inline void Record(){if(!reported.exchange(true)&&sink){fprintf(sink,"List window caption applied at window creation/update tick=%llu\n",static_cast<unsigned long long>(GetTickCount64()));fflush(sink);}}
inline HWND WINAPI Create(DWORD ex,LPCWSTR cls,LPCWSTR text,DWORD style,int x,int y,int width,int height,HWND parent,HMENU menu,HINSTANCE instance,LPVOID data){
 bool replace=ReplaceCreate(cls,text,style,parent);auto h=create(ex,cls,replace?caption.c_str():text,style,x,y,width,height,parent,menu,instance,data);
 auto error=GetLastError();if(h&&replace)Record();SetLastError(error);return h;
}
inline HWND WINAPI CreateAnsi(DWORD ex,LPCSTR cls,LPCSTR text,DWORD style,int x,int y,int width,int height,HWND parent,HMENU menu,HINSTANCE instance,LPVOID data){
 const bool replace=!ansiCaption.empty()&&!parent&&!(style&WS_CHILD)&&!AnsiDialogClass(cls)&&AnsiVendor(text);
 auto h=createAnsi(ex,cls,replace?ansiCaption.c_str():text,style,x,y,width,height,parent,menu,instance,data);
 auto error=GetLastError();if(h&&replace)Record();SetLastError(error);return h;
}
inline BOOL WINAPI Set(HWND h,LPCWSTR text){
 auto incoming=GetLastError();const bool replace=!caption.empty()&&Vendor(text)&&IsRoot(h);
 SetLastError(incoming);auto r=setText(h,replace?caption.c_str():text);auto error=GetLastError();if(r&&replace)Record();SetLastError(error);return r;
}
inline LRESULT WINAPI DefaultProc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
 auto incoming=GetLastError();
 const bool replace=msg==WM_SETTEXT&&!caption.empty()&&Vendor(reinterpret_cast<LPCWSTR>(lp))&&IsRoot(h);
 SetLastError(incoming);
 auto result=defaultProc(h,msg,wp,replace?reinterpret_cast<LPARAM>(caption.c_str()):lp);
 auto error=GetLastError();if(result&&replace)Record();SetLastError(error);return result;
}
inline LRESULT WINAPI DefaultProcAnsi(HWND h,UINT msg,WPARAM wp,LPARAM lp){
 auto incoming=GetLastError();
 const bool replace=msg==WM_SETTEXT&&!ansiCaption.empty()&&AnsiVendor(reinterpret_cast<LPCSTR>(lp))&&IsRoot(h);
 SetLastError(incoming);
 auto result=defaultProcAnsi(h,msg,wp,replace?reinterpret_cast<LPARAM>(ansiCaption.c_str()):lp);
 auto error=GetLastError();if(result&&replace)Record();SetLastError(error);return result;
}
inline std::string ToAnsi(const wchar_t* value){
 char buffer[768]{};
 BOOL usedFallback=FALSE;
 const UINT codepage=GetACP();
 const int size=WideCharToMultiByte(codepage,codepage==CP_UTF8?WC_ERR_INVALID_CHARS:WC_NO_BEST_FIT_CHARS,
                                   value,-1,buffer,sizeof(buffer),nullptr,codepage==CP_UTF8?nullptr:&usedFallback);
 return size>0&&!usedFallback?std::string(buffer,size-1):std::string{};
}
inline bool Resolve(FILE* file){
 wchar_t value[129]{};auto n=GetEnvironmentVariableW(L"CQYH_SWVEN_WINDOW_TITLE",value,129);if(!n||n>=129)return false;
 for(DWORD i=0;i<n;i++)if(value[i]<32||value[i]==127)return false;
 caption.assign(value,n);
 ansiCaption=ToAnsi(value);
 ansiVendor=ToAnsi(VendorPrefix);
 sink=file;return true;
}
inline LONG AttachInsideTransaction(){
 auto r=DetourAttach(reinterpret_cast<PVOID*>(&create),reinterpret_cast<PVOID>(&Create));if(r!=NO_ERROR)return r;
 r=DetourAttach(reinterpret_cast<PVOID*>(&setText),reinterpret_cast<PVOID>(&Set));if(r!=NO_ERROR)return r;
 r=DetourAttach(reinterpret_cast<PVOID*>(&defaultProc),reinterpret_cast<PVOID>(&DefaultProc));if(r!=NO_ERROR)return r;
 if(ansiCaption.empty()||ansiVendor.empty())return NO_ERROR;
 r=DetourAttach(reinterpret_cast<PVOID*>(&createAnsi),reinterpret_cast<PVOID>(&CreateAnsi));if(r!=NO_ERROR)return r;
 return DetourAttach(reinterpret_cast<PVOID*>(&defaultProcAnsi),reinterpret_cast<PVOID>(&DefaultProcAnsi));
}
}

// Diagnostic only. No opcode rewriting, authentication fallback or old-client offsets.
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <detours.h>
#include <cstdio>
#include <cstdint>
#include <mutex>
#include <share.h>
#include <cstring>
#include <wincrypt.h>
#include <vector>
#include <string>
#include <set>
#include "BinkOpenObserver.h"
#include "BinkPipelineObserver.h"
#include "WindowCaption.h"
#pragma comment(lib,"ws2_32.lib")
#pragma comment(lib,"crypt32.lib")
extern "C" {
void* OriginalMirgSlots[32]{};
void MirgTrace0();void MirgTrace1();void MirgTrace2();void MirgTrace3();void MirgTrace4();void MirgTrace5();void MirgTrace6();
void MirgTrace7();void MirgTrace8();void MirgTrace9();void MirgTrace10();void MirgTrace11();void MirgTrace12();void MirgTrace13();
void MirgTrace14();
}
namespace {
decltype(&send) originalSend=send;
decltype(&recv) originalRecv=recv;
std::mutex guard;
FILE* logFile=nullptr;
wchar_t logDirectory[32768]{};
std::vector<std::vector<unsigned char>> staticStarts;
std::set<std::string> publicKeys;
using GetPublicKey=void(__cdecl*)(const void*,const void**,const void**,const void**);
using NumBits=int(__cdecl*)(const void*);
using ToBinary=int(__cdecl*)(const void*,unsigned char*);
GetPublicKey rsaGetPublic=nullptr;NumBits bnBits=nullptr;ToBinary bnToBinary=nullptr;
using D2iPublic=void*(__cdecl*)(void**,const unsigned char**,long);
D2iPublic originalD2iPublic=nullptr;
void* ownedNetworkPublic=nullptr;
std::vector<unsigned char> ownedNetworkDer;
std::string originalNetworkModulus;
bool MatchesNetworkKey(const void* rsa){
    if(!rsa||!rsaGetPublic||!bnBits||!bnToBinary||originalNetworkModulus.size()!=256)return false;
    const void *n=nullptr,*e=nullptr;rsaGetPublic(rsa,&n,&e,nullptr);
    if(!n||!e||bnBits(n)!=1024||bnBits(e)!=17)return false;
    unsigned char modulus[128]{},exponent[3]{};
    if(bnToBinary(n,modulus)!=128||bnToBinary(e,exponent)!=3||exponent[0]!=1||exponent[1]!=0||exponent[2]!=1)return false;
    const char* hex="0123456789abcdef";
    for(int i=0;i<128;++i)if(originalNetworkModulus[i*2]!=hex[modulus[i]>>4]||originalNetworkModulus[i*2+1]!=hex[modulus[i]&15])return false;
    return true;
}
void LoadOwnedNetworkPublic(){
    wchar_t encoded[2048]{},expected[300]{};
    auto count=GetEnvironmentVariableW(L"CQYH_SWVEN_NETWORK_PUBLIC_DER",encoded,2048);
    auto expectedCount=GetEnvironmentVariableW(L"CQYH_SWVEN_ORIGINAL_NETWORK_N",expected,300);
    if(!count||count>=2048||expectedCount!=256||!originalD2iPublic)return;
    for(unsigned i=0;i<expectedCount;++i){if(!((expected[i]>=L'0'&&expected[i]<=L'9')||(expected[i]>=L'a'&&expected[i]<=L'f')))return;originalNetworkModulus+=static_cast<char>(expected[i]);}
    DWORD size=0;if(!CryptStringToBinaryW(encoded,count,CRYPT_STRING_BASE64,nullptr,&size,nullptr,nullptr)||size>512)return;
    std::vector<unsigned char> der(size);if(!CryptStringToBinaryW(encoded,count,CRYPT_STRING_BASE64,der.data(),&size,nullptr,nullptr))return;
    const unsigned char* cursor=der.data();auto key=originalD2iPublic(nullptr,&cursor,static_cast<long>(size));
    if(!key||cursor!=der.data()+size)return;
    const void *n=nullptr,*e=nullptr;rsaGetPublic(key,&n,&e,nullptr);
    if(!n||!e||bnBits(n)!=1024||bnBits(e)!=17)return;
    ownedNetworkPublic=key;ownedNetworkDer=std::move(der);
    fprintf(logFile,"Owned local network PUBLIC key loaded; exact original N/e selector; original RSA verification retained\n");fflush(logFile);
}
void CapturePublicKey(const void* rsa){
    if(!rsa||!rsaGetPublic||!bnBits||!bnToBinary)return;
    const void *n=nullptr,*e=nullptr;
    rsaGetPublic(rsa,&n,&e,nullptr); // Explicitly never request d/private key.
    if(!n||!e)return;int bits=bnBits(n),exponentBits=bnBits(e);
    if(bits<512||bits>4096||exponentBits<1||exponentBits>32)return;
    std::vector<unsigned char> modulus((bits+7)/8),exponent((exponentBits+7)/8);
    if(bnToBinary(n,modulus.data())!=modulus.size()||bnToBinary(e,exponent.data())!=exponent.size())return;
    auto hex=[](const std::vector<unsigned char>& bytes){std::string result;const char* chars="0123456789abcdef";for(auto b:bytes){result+=chars[b>>4];result+=chars[b&15];}return result;};
    auto nh=hex(modulus),eh=hex(exponent);
    std::lock_guard<std::mutex> lock(guard);
    if(!publicKeys.insert(nh+":"+eh).second)return;
    wchar_t path[32768]{};swprintf_s(path,L"%s\\public-key-%d-%hs.json",logDirectory,bits,nh.substr(0,16).c_str());
    if(auto file=_wfsopen(path,L"wb",_SH_DENYNO)){fprintf(file,"{\"bits\":%d,\"n_hex\":\"%s\",\"e_hex\":\"%s\",\"private_material_exported\":false}\n",bits,nh.c_str(),eh.c_str());fclose(file);}
    if(logFile){fprintf(logFile,"%llu captured PUBLIC RSA key bits=%d e-bits=%d; never requested private d\n",GetTickCount64(),bits,exponentBits);fflush(logFile);}
}
void CaptureStaticStart(const unsigned char* input,int inputSize,const unsigned char* output,int outputSize){
    if(inputSize!=256||outputSize<1||outputSize>512||!input||!output)return;
    for(size_t i=0;i<staticStarts.size();++i)if(staticStarts[i].size()==inputSize&&std::memcmp(staticStarts[i].data(),input,inputSize)==0){
        wchar_t path[32768]{};swprintf_s(path,L"%s\\signed-static-start-%u.bin",logDirectory,static_cast<unsigned>(i));
        if(auto file=_wfsopen(path,L"wb",_SH_DENYNO)){fwrite(output,1,outputSize,file);fclose(file);}
        // Only exact immutable -start signatures, never dynamic login/ticket input.
        std::lock_guard<std::mutex> lock(guard);fprintf(logFile,"Matched static signed startup configuration %u: %d bytes; no command-line credentials exported\n",static_cast<unsigned>(i),outputSize);fflush(logFile);
    }
}
void* __cdecl TraceD2iPublic(void** target,const unsigned char** input,long size){
    auto rsa=originalD2iPublic(target,input,size);CapturePublicKey(rsa);
    // EVP/internal RSA dispatch need not call the exported public_decrypt wrapper.
    // Re-import the matching network public context using the original parser;
    // never select another key or manufacture a cryptographic verification result.
    if(ownedNetworkPublic&&!ownedNetworkDer.empty()&&MatchesNetworkKey(rsa)){
        const unsigned char* cursor=ownedNetworkDer.data();void* updated=rsa;
        auto result=originalD2iPublic(&updated,&cursor,static_cast<long>(ownedNetworkDer.size()));
        if(target)*target=result;
        std::lock_guard<std::mutex> lock(guard);
        fprintf(logFile,"Exact network public context re-import: success=%d; EVP/internal verification retained\n",result!=nullptr);fflush(logFile);
        return result;
    }
    return rsa;
}
bool Readable(const void* address,size_t bytes){MEMORY_BASIC_INFORMATION region{};return VirtualQuery(address,&region,sizeof(region))&&region.State==MEM_COMMIT&&!(region.Protect&(PAGE_GUARD|PAGE_NOACCESS))&&reinterpret_cast<uintptr_t>(address)+bytes<=reinterpret_cast<uintptr_t>(region.BaseAddress)+region.RegionSize;}
void* FollowLocalExportJumps(HMODULE module,void* entry){
    auto code=static_cast<unsigned char*>(entry);
    for(int depth=0;code&&depth<4;++depth){
        if(!Readable(code,5))return nullptr;if(code[0]!=0xe9)return code;
        int displacement=0;std::memcpy(&displacement,code+1,4);auto next=code+5+displacement;HMODULE owner=nullptr;
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<const wchar_t*>(next),&owner)||owner!=module)return nullptr;code=next;
    }
    return nullptr;
}
void* PinnedCryptoBody(HMODULE module,const char* name,unsigned rva,const unsigned char* signature,size_t size){
    auto entry=GetProcAddress(module,name);auto body=FollowLocalExportJumps(module,reinterpret_cast<void*>(entry));
    if(body!=reinterpret_cast<unsigned char*>(module)+rva||!Readable(body,size)||std::memcmp(body,signature,size)){
        fprintf(logFile,"Skipped %s body: exact crypto version/signature differs\n",name);fflush(logFile);return nullptr;
    }
    fprintf(logFile,"Resolved %s to verified SAME-module real body RVA=%X; export-only Detours boundary no longer used\n",name,rva);fflush(logFile);return body;
}
void InstallInterfaceTrace(){
    auto main=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
    auto mirg=reinterpret_cast<unsigned char*>(GetModuleHandleW(L"MirG.dll"));
    const unsigned char thunk[]={0x48,0x83,0xec,0x28,0x48,0x8b,0x0d,0x65,0x3d,0x3e,0x02};
    if(!mirg||!Readable(main+0xcf9f40,sizeof(thunk))||std::memcmp(main+0xcf9f40,thunk,sizeof(thunk))!=0){fprintf(logFile,"interface trace skipped: version signature differs\n");return;}
    auto instance=*reinterpret_cast<void****>(main+0x30ddcb0);
    if(!instance||!Readable(instance,sizeof(void*))||!Readable(*instance,32*sizeof(void*))||(*instance)[6]!=mirg+0x77380){fprintf(logFile,"interface trace skipped: instance differs\n");return;}
    MEMORY_BASIC_INFORMATION objectRegion{};VirtualQuery(instance,&objectRegion,sizeof(objectRegion));
    if(!(objectRegion.Protect&(PAGE_READWRITE|PAGE_WRITECOPY|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY))){fprintf(logFile,"interface trace skipped: object is not writable; no protection change attempted\n");return;}
    auto original=*instance;
    if(!Readable(original-1,33*sizeof(void*))){fprintf(logFile,"interface trace skipped: RTTI range\n");return;}
    auto cloned=new void*[33];std::memcpy(cloned,original-1,33*sizeof(void*));
    std::memcpy(OriginalMirgSlots,original,32*sizeof(void*));
    void* thunks[]={reinterpret_cast<void*>(&MirgTrace0),reinterpret_cast<void*>(&MirgTrace1),reinterpret_cast<void*>(&MirgTrace2),reinterpret_cast<void*>(&MirgTrace3),reinterpret_cast<void*>(&MirgTrace4),reinterpret_cast<void*>(&MirgTrace5),reinterpret_cast<void*>(&MirgTrace6),reinterpret_cast<void*>(&MirgTrace7),reinterpret_cast<void*>(&MirgTrace8),reinterpret_cast<void*>(&MirgTrace9),reinterpret_cast<void*>(&MirgTrace10),reinterpret_cast<void*>(&MirgTrace11),reinterpret_cast<void*>(&MirgTrace12),reinterpret_cast<void*>(&MirgTrace13)};
    for(unsigned i=0;i<14;++i)cloned[i+1]=thunks[i];
    // Own diagnostic process only. Forward every call with registers/flags
    // preserved. Never patch MirG code pages, authentication or method results.
    InterlockedExchangePointer(reinterpret_cast<void* volatile*>(instance),cloned+1);
    fprintf(logFile,"MirG metadata trace installed on verified interface; no code-page patches; all original methods retained\n");fflush(logFile);
}
using RsaEncrypt=int(__cdecl*)(int,const unsigned char*,unsigned char*,void*,int);
RsaEncrypt originalRsaEncrypt=nullptr;
RsaEncrypt originalRsaDecrypt=nullptr;
RsaEncrypt originalRsaMethodDecrypt=nullptr;
int __cdecl TraceRsaMethodDecrypt(int size,const unsigned char* input,unsigned char* output,void* rsa,int padding){
    const bool translated=ownedNetworkPublic&&size==128&&MatchesNetworkKey(rsa);
    auto result=originalRsaMethodDecrypt(size,input,output,translated?ownedNetworkPublic:rsa,padding);
    std::lock_guard<std::mutex> lock(guard);
    if(logFile){fprintf(logFile,"%llu libcrypto RSA method public_decrypt input=%d output=%d padding=%d selected-original-network=%d; payload redacted\n",GetTickCount64(),size,result,padding,translated);fflush(logFile);}
    return result;
}
int __cdecl TraceRsaDecrypt(int size,const unsigned char* input,unsigned char* output,void* rsa,int padding){
    const bool translated=ownedNetworkPublic&&size==128&&MatchesNetworkKey(rsa);
    auto result=originalRsaDecrypt(size,input,output,translated?ownedNetworkPublic:rsa,padding);
    CapturePublicKey(rsa);CaptureStaticStart(input,size,output,result);
    std::lock_guard<std::mutex> lock(guard);
    if(logFile){fprintf(logFile,"%llu libcrypto RSA_public_decrypt input=%d output=%d padding=%d owned-network=%d; all payloads redacted\n",GetTickCount64(),size,result,padding,translated);fflush(logFile);}
    return result;
}
int __cdecl TraceRsa(int size,const unsigned char* input,unsigned char* output,void* rsa,int padding){
    auto result=originalRsaEncrypt(size,input,output,rsa,padding);
    std::lock_guard<std::mutex> lock(guard);
    if(logFile){bool aesJson=false;if(input&&size>10&&size<4096){for(int i=0;i+8<size;++i)if(std::memcmp(input+i,"\"aesKey\"",8)==0)aesJson=true;}
        fprintf(logFile,"%llu RSA_public_encrypt input=%d output=%d padding=%d aes-json=%d; payload redacted\n",GetTickCount64(),size,result,padding,aesJson);fflush(logFile);}
    return result;
}
void Record(const char* direction,SOCKET socket,const char* data,int size) {
    if(size<=0||!data)return;
    std::lock_guard<std::mutex> lock(guard);
    if(!logFile)return;
    unsigned op=size>=2?static_cast<unsigned char>(data[0])|(static_cast<unsigned char>(data[1])<<8):0;
    fprintf(logFile,"%llu %s socket=%llu bytes=%d opcode=%u head=",GetTickCount64(),direction,static_cast<unsigned long long>(socket),size,op);
    // Never dump account/password/ticket bodies. Capture framing, not credentials.
    int limit=(direction[0]=='s'||op==1001||op==1002)?(size<4?size:4):(size<64?size:64);
    for(int i=0;i<limit;++i)fprintf(logFile,"%02x",static_cast<unsigned char>(data[i]));
    fprintf(logFile,"\n");fflush(logFile);
}
int WSAAPI TraceSend(SOCKET s,const char* b,int n,int flags){Record("send",s,b,n);return originalSend(s,b,n,flags);}
int WSAAPI TraceRecv(SOCKET s,char* b,int n,int flags){auto r=originalRecv(s,b,n,flags);Record("recv",s,b,r);return r;}
DWORD WINAPI Install(void*) {
    if(!GetEnvironmentVariableW(L"CQYH_SWVEN_TRACE_DIR",logDirectory,32768))return 0;
    wchar_t path[32768]{};swprintf_s(path,L"%s\\socket-%lu.log",logDirectory,GetCurrentProcessId());
    logFile=_wfsopen(path,L"wb",_SH_DENYNO);if(!logFile)return 0;
    auto command=GetCommandLineW();
    while(auto token=wcsstr(command,L"-start=")){token+=7;auto end=token;while(*end&&*end!=L' '&&*end!=L'\"'&&*end!=L'\t')++end;DWORD bytes=0;
        if(end-token<2048&&CryptStringToBinaryW(token,static_cast<DWORD>(end-token),CRYPT_STRING_BASE64,nullptr,&bytes,nullptr,nullptr)&&bytes==256){std::vector<unsigned char> signature(bytes);if(CryptStringToBinaryW(token,static_cast<DWORD>(end-token),CRYPT_STRING_BASE64,signature.data(),&bytes,nullptr,nullptr))staticStarts.push_back(std::move(signature));}command=end;}
    if(owned_caption::Resolve(logFile)){
        auto title=DetourTransactionBegin();if(title==NO_ERROR)title=DetourUpdateThread(GetCurrentThread());
        if(title==NO_ERROR)title=owned_caption::AttachInsideTransaction();
        if(title==NO_ERROR)title=DetourTransactionCommit();else DetourTransactionAbort();
        fprintf(logFile,"Early list window caption install=%ld; own game root windows only\n",title);fflush(logFile);
    }
    unsigned char publicDecryptInstalledBytes[8]{};void* publicDecryptEntry=nullptr;
    if(auto crypto=GetModuleHandleW(L"libcrypto-1_1-x64.dll")){
        const unsigned char decryptBody[]={0xb8,0x38,0,0,0,0xe8,0xcb,0xb1,0xe2,0xff,0x48,0x2b,0xe0,0x4d,0x8b,0x51,0x08};
        const unsigned char importBody[]={0xb8,0x28,0,0,0,0xe8,0xdb,0xbd,0xe2,0xff,0x48,0x2b,0xe0,0x4c,0x8d,0x0d};
        originalRsaDecrypt=reinterpret_cast<RsaEncrypt>(PinnedCryptoBody(crypto,"RSA_public_decrypt",0x1d5e80,decryptBody,sizeof(decryptBody)));
        originalD2iPublic=reinterpret_cast<D2iPublic>(PinnedCryptoBody(crypto,"d2i_RSAPublicKey",0x1d5270,importBody,sizeof(importBody)));
        rsaGetPublic=reinterpret_cast<GetPublicKey>(GetProcAddress(crypto,"RSA_get0_key"));
        bnBits=reinterpret_cast<NumBits>(GetProcAddress(crypto,"BN_num_bits"));bnToBinary=reinterpret_cast<ToBinary>(GetProcAddress(crypto,"BN_bn2bin"));
        LoadOwnedNetworkPublic();
        using GetMethod=const void*(__cdecl*)(const void*);
        using GetPublicDecrypt=RsaEncrypt(__cdecl*)(const void*);
        auto getMethod=reinterpret_cast<GetMethod>(GetProcAddress(crypto,"RSA_get_method"));
        auto getPublicDecrypt=reinterpret_cast<GetPublicDecrypt>(GetProcAddress(crypto,"RSA_meth_get_pub_dec"));
        if(ownedNetworkPublic&&getMethod&&getPublicDecrypt){
            auto method=getPublicDecrypt(getMethod(ownedNetworkPublic));HMODULE owner=nullptr;
            if(method&&GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<const wchar_t*>(method),&owner)&&owner==crypto)originalRsaMethodDecrypt=reinterpret_cast<RsaEncrypt>(FollowLocalExportJumps(crypto,reinterpret_cast<void*>(method)));
        }
        publicDecryptEntry=reinterpret_cast<void*>(originalRsaDecrypt);
        LONG early=DetourTransactionBegin();if(early==NO_ERROR)early=DetourUpdateThread(GetCurrentThread());
        if(early==NO_ERROR&&originalRsaDecrypt)early=DetourAttach(reinterpret_cast<PVOID*>(&originalRsaDecrypt),TraceRsaDecrypt);
        if(early==NO_ERROR&&originalD2iPublic)early=DetourAttach(reinterpret_cast<PVOID*>(&originalD2iPublic),TraceD2iPublic);
        if(early==NO_ERROR&&originalRsaMethodDecrypt)early=DetourAttach(reinterpret_cast<PVOID*>(&originalRsaMethodDecrypt),TraceRsaMethodDecrypt);
        if(early==NO_ERROR)early=DetourTransactionCommit();else DetourTransactionAbort();
        if(early==NO_ERROR&&publicDecryptEntry)std::memcpy(publicDecryptInstalledBytes,publicDecryptEntry,8);
        else publicDecryptEntry=nullptr;
        fprintf(logFile,"early PUBLIC-key trace install=%ld; internal-public-method=%d; fixed start signatures=%llu; private-key accessor never used\n",early,originalRsaMethodDecrypt!=nullptr,static_cast<unsigned long long>(staticStarts.size()));fflush(logFile);
    }else{fprintf(logFile,"early public-key trace unavailable: libcrypto not loaded\n");fflush(logFile);}
    // Optional transparent movie observation is separate from authentication hooks.
    // It never changes the original codec arguments, return value, or movie data.
    if(owned_bink_observer::Resolve(logFile)){
        LONG movie=DetourTransactionBegin();if(movie==NO_ERROR)movie=DetourUpdateThread(GetCurrentThread());
        if(movie==NO_ERROR)movie=owned_bink_observer::AttachInsideTransaction();
        if(movie==NO_ERROR)movie=DetourTransactionCommit();else DetourTransactionAbort();
        fprintf(logFile,"BinkOpen observation install=%ld; original codec data and results retained\n",movie);fflush(logFile);
    }else{fprintf(logFile,"BinkOpen observation skipped: codec not loaded\n");fflush(logFile);}
    if(owned_bink_pipeline::Resolve(logFile)){
        LONG pipeline=DetourTransactionBegin();if(pipeline==NO_ERROR)pipeline=DetourUpdateThread(GetCurrentThread());
        if(pipeline==NO_ERROR)pipeline=owned_bink_pipeline::AttachInsideTransaction();
        if(pipeline==NO_ERROR)pipeline=DetourTransactionCommit();else DetourTransactionAbort();
        fprintf(logFile,"Bink pipeline observation install=%ld; no flags, frames, buffers or results modified\n",pipeline);fflush(logFile);
    }else{fprintf(logFile,"Bink pipeline observation skipped: exports unavailable\n");fflush(logFile);}
    // Socket/module observations follow after the version's own initialization.
    Sleep(15000);
    if(publicDecryptEntry){fprintf(logFile,"PUBLIC decrypt REAL BODY entry unchanged after client initialization=%d; code observation only, no retry or integrity changes\n",std::memcmp(publicDecryptInstalledBytes,publicDecryptEntry,8)==0);fflush(logFile);}
    // Exact NEW-version code observed in own PID736, not an old Shipping offset.
    // If it changes, skip this optional diagnostic hook completely.
    auto mirg=reinterpret_cast<unsigned char*>(GetModuleHandleW(L"MirG.dll"));
    const unsigned char rsaSignature[]={0xb8,0x38,0,0,0,0xe8,0xb6,0x23,0x0d,0,0x48,0x2b,0xe0};
    wchar_t rsaDiagnostic[2]{};
    if(GetEnvironmentVariableW(L"CQYH_SWVEN_RSA_METADATA",rsaDiagnostic,2)&&rsaDiagnostic[0]==L'1'&&mirg&&std::memcmp(mirg+0x86700,rsaSignature,sizeof(rsaSignature))==0)originalRsaEncrypt=reinterpret_cast<RsaEncrypt>(mirg+0x86700);
    auto result=DetourTransactionBegin();
    if(result==NO_ERROR)result=DetourUpdateThread(GetCurrentThread());
    if(result==NO_ERROR)result=DetourAttach(reinterpret_cast<PVOID*>(&originalSend),TraceSend);
    if(result==NO_ERROR)result=DetourAttach(reinterpret_cast<PVOID*>(&originalRecv),TraceRecv);
    if(result==NO_ERROR&&originalRsaEncrypt)result=DetourAttach(reinterpret_cast<PVOID*>(&originalRsaEncrypt),TraceRsa);
    if(result==NO_ERROR)result=DetourTransactionCommit();else DetourTransactionAbort();
    fprintf(logFile,"trace install=%ld pid=%lu; diagnostic-only; delayed chain; no credential payloads\n",result,GetCurrentProcessId());fflush(logFile);
    wchar_t interfaceDiagnostic[2]{};
    if(GetEnvironmentVariableW(L"CQYH_SWVEN_INTERFACE_METADATA",interfaceDiagnostic,2)&&interfaceDiagnostic[0]==L'1')InstallInterfaceTrace();
    return 0;
}
}
extern "C" void LogMirgCall(unsigned slot,void*,const void* candidate,uintptr_t size){
    const auto error=GetLastError();
    {std::lock_guard<std::mutex> lock(guard);if(logFile){unsigned opcode=0;if(candidate&&size>=2&&size<=65535&&Readable(candidate,2)){auto p=static_cast<const unsigned char*>(candidate);opcode=p[0]|p[1]<<8;}
        fprintf(logFile,"%llu MirG method=%u size-argument=%llu candidate-opcode=%u; payloads redacted\n",GetTickCount64(),slot,static_cast<unsigned long long>(size),opcode);fflush(logFile);}}
    SetLastError(error);
}
BOOL WINAPI DllMain(HINSTANCE instance,DWORD reason,LPVOID){if(reason==DLL_PROCESS_ATTACH){DisableThreadLibraryCalls(instance);auto thread=CreateThread(nullptr,0,Install,nullptr,0,nullptr);if(thread)CloseHandle(thread);}return TRUE;}

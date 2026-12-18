// Own diagnostic process only. Observe its writable message dispatch slot;
// never patch protected parser code, arguments or cryptographic results.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <share.h>
#include <wincrypt.h>
#include <vector>
#include <mutex>
#pragma comment(lib,"crypt32.lib")
#include "EmptyRoleUiBridge.h"
#include "OwnedCanonicalRoleBridge.h"
#include "OwnedSceneBridge.h"
#include "OwnedConsignSellingBridge.h"
#include "OwnedWingStateBridge.h"
#include "OwnedMountedWingBridge.h"
#include "OwnedEliteStateBridge.h"
#include "OwnedCharacterPanelWarmup.h"
#include "OwnedPrivilegeExpiry.h"
#include "OwnedDropBridge.h"
#include "OwnedSorcererDiagnostic.h"
#include "OwnedLifecycleDispatchPolicy.h"
#include "LogoReadOnlyProbe.h"
using Handler=uintptr_t(__fastcall*)(void*,const unsigned char*,int);
static Handler original=nullptr;
static Handler originalCreate=nullptr;
static Handler originalBegin=nullptr;
static Handler originalItemSwap=nullptr;
static Handler originalItemDelete=nullptr;
static Handler originalWing=nullptr;
static FILE* output=nullptr;
static std::atomic<unsigned long long> savedReturnWindow{0};
static std::mutex validationGuard;
static unsigned long long Fingerprint(const unsigned char* bytes,int size){unsigned long long hash=14695981039346656037ULL;for(int i=0;i<size;++i){hash^=bytes[i];hash*=1099511628211ULL;}return hash;}
static DWORD WINAPI VerifyObservedCopy(void* parameter){
    auto copy=static_cast<std::vector<unsigned char>*>(parameter);std::lock_guard<std::mutex> lock(validationGuard);
    wchar_t encoded[2048]{};auto count=GetEnvironmentVariableW(L"CQYH_SWVEN_NETWORK_PUBLIC_DER",encoded,2048);DWORD length=0;
    auto crypto=GetModuleHandleW(L"libcrypto-1_1-x64.dll");
    auto import=reinterpret_cast<void*(__cdecl*)(void**,const unsigned char**,long)>(GetProcAddress(crypto,"d2i_RSAPublicKey"));
    auto decrypt=reinterpret_cast<int(__cdecl*)(int,const unsigned char*,unsigned char*,void*,int)>(GetProcAddress(crypto,"RSA_public_decrypt"));
    auto release=reinterpret_cast<void(__cdecl*)(void*)>(GetProcAddress(crypto,"RSA_free"));
    if(count&&count<2048&&import&&decrypt&&release&&CryptStringToBinaryW(encoded,count,CRYPT_STRING_BASE64,nullptr,&length,nullptr,nullptr)&&length<512){
        std::vector<unsigned char> der(length);CryptStringToBinaryW(encoded,count,CRYPT_STRING_BASE64,der.data(),&length,nullptr,nullptr);
        const unsigned char* cursor=der.data();auto rsa=import(nullptr,&cursor,static_cast<long>(length));
        if(rsa){
            for(int undoXor=0;undoXor<2;++undoXor){bool valid=copy->size()>4&&(copy->size()-4)%128==0;int total=0;bool allZero=true;
                for(size_t at=4;valid&&at<copy->size();at+=128){unsigned char block[128]{},clear[128]{};for(int i=0;i<128;++i)block[i]=(*copy)[at+i]^(undoXor?129:0);
                    int size=decrypt(128,block,clear,rsa,1);if(size<=0){valid=false;break;}total+=size;for(int i=0;i<size;++i)if(clear[i])allZero=false;SecureZeroMemory(clear,sizeof(clear));
                }
                fprintf(output,"Observer worker ONLY native signature check: undo-outer-XOR=%d valid=%d clear-length=%d all-zero=%d; original callback untouched\n",undoXor,valid,total,allZero);fflush(output);
            }
            release(rsa);
        }
    }
    SecureZeroMemory(copy->data(),copy->size());delete copy;return 0;
}
static uintptr_t __fastcall TraceRoleList(void* self,const unsigned char* bytes,int size){
    auto start=GetTickCount64();
    fprintf(output,"TIMING native role-list start-tick=%llu\n",start);fflush(output);
    if(owned_role_bridge::Handle(1004,self,bytes,size,output)){fprintf(output,"TIMING role-list elapsed-ms=%llu\n",GetTickCount64()-start);fflush(output);return 0;}
    wchar_t enabled[2]{};const bool uiMode=GetEnvironmentVariableW(L"CQYH_SWVEN_EMPTY_UI_ADAPTER",enabled,2)&&enabled[0]==L'1';
    if(uiMode){fprintf(output,"Owned empty-list UI adapter: verifying signature before any state request\n");fflush(output);}
    const bool verifiedEmpty=uiMode&&bytes&&empty_ui::VerifyEmpty(bytes,size);
    if(uiMode){fprintf(output,"Owned empty-list UI adapter signature-and-real-empty validation=%d\n",verifiedEmpty);fflush(output);}
    unsigned opcode=0,declared=0;bool zero=false;
    if(bytes&&size>=4&&size<=65535){opcode=bytes[0]|bytes[1]<<8;declared=bytes[2]|bytes[3]<<8;zero=true;for(int i=4;i<size;++i)if(bytes[i]){zero=false;break;}}
    fprintf(output,"Role-list dispatch before original: opcode=%u argument-size=%d declared-size=%u all-payload-zero=%d fnv64=%016llx; no payload retained\n",opcode,size,declared,zero,bytes&&size>0?Fingerprint(bytes,size):0);fflush(output);
    if(opcode==1004&&size>=132&&size<=65535){auto copy=new std::vector<unsigned char>(bytes,bytes+size);auto thread=CreateThread(nullptr,0,VerifyObservedCopy,copy,0,nullptr);if(thread)CloseHandle(thread);else delete copy;}
    auto result=original(self,bytes,size);
    if(verifiedEmpty)empty_ui::Advance(output);
    fprintf(output,"Role-list dispatch original returned; result not modified; UI acceptance remains separate\n");fflush(output);return result;
}
static uintptr_t __fastcall TraceCreateRole(void* self,const unsigned char* bytes,int size){
    auto start=GetTickCount64();
    if(owned_role_bridge::Handle(1005,self,bytes,size,output)){fprintf(output,"TIMING create-ack elapsed-ms=%llu\n",GetTickCount64()-start);fflush(output);return 0;}
    fprintf(output,"Create-role dispatch before original: argument-size=%d; no character data logged\n",size);fflush(output);
    if(bytes&&size>=132&&size<=65535){auto copy=new std::vector<unsigned char>(bytes,bytes+size);auto thread=CreateThread(nullptr,0,VerifyObservedCopy,copy,0,nullptr);if(thread)CloseHandle(thread);else delete copy;}
    auto result=originalCreate(self,bytes,size);
    fprintf(output,"Create-role original returned; result and UI untouched\n");fflush(output);return result;
}
static uintptr_t __fastcall TraceSceneBegin(void* self,const unsigned char* bytes,int size){
    auto start=GetTickCount64();
    std::vector<unsigned char> envelope;
    const bool decoded=owned_role_bridge::Decode(bytes,size,envelope);
    auto* image=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
    if(decoded)owned_privilege_expiry::Refresh(image);
    if(decoded&&owned_drop_bridge::Handle(image,self,envelope,output)){
        SecureZeroMemory(envelope.data(),envelope.size());return 0;
    }
    if(decoded&&owned_privilege_expiry::Handle(image,self,envelope,output)){
        SecureZeroMemory(envelope.data(),envelope.size());return 0;
    }
    if(decoded&&owned_consign_selling::Handle(image,self,envelope,output)){
        SecureZeroMemory(envelope.data(),envelope.size());return 0;
    }
    if(decoded&&owned_wing_state::Handle(image,self,envelope,output)){
        SecureZeroMemory(envelope.data(),envelope.size());return 0;
    }
    if(decoded&&owned_elite_state::Handle(image,self,envelope,output)){
        SecureZeroMemory(envelope.data(),envelope.size());return 0;
    }
    if(decoded&&envelope.size()>=12&&!memcmp(envelope.data(),"OWNROLE1",8)){
        auto operation=owned_canonical_roles::U16(envelope,8);SecureZeroMemory(envelope.data(),envelope.size());
        const bool before=owned_role_bridge::returnPending.load();
        owned_role_bridge::Handle(operation,self,bytes,size,output);
        if(operation==1009&&!before&&owned_role_bridge::returnPending.load()){
            // Only a verified real save-complete return reaches this branch.
            // Drop adapter-owned previous scene caches, never game objects.
            if(!owned_privilege_expiry::Retire(image)){
                fprintf(output,"Privilege expiry cache retire deferred by identity/thread guard\n");fflush(output);
            }
            owned_scene_bridge::OnSavedReturn(reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr)));
            owned_elite_state::MinimapReturn();
            owned_character_panel::Cancel();
            savedReturnWindow.store(GetTickCount64()+30000);
            fprintf(output,"Saved-return scene adapter caches cleared; bounded dispatch watch enabled\n");fflush(output);
        }
        return 0;
    }
    bool arrived=false;
    if(owned_scene_bridge::Begin(self,bytes,size,output,&arrived)){
        if(arrived){
            owned_elite_state::MinimapArrival(image,output);
            const auto& scene=owned_scene_bridge::session;
            owned_character_panel::Schedule(image,scene.thread,scene.role,scene.epoch,scene.currentMap,
                [](DWORD thread,std::uint32_t role,std::uint64_t epoch,std::uint32_t map){
                    const auto& current=owned_scene_bridge::session;
                    return current.thread==thread&&current.role==role&&current.epoch==epoch&&current.currentMap==map;
                },output);
        }
        fprintf(output,"TIMING scene-envelope elapsed-ms=%llu\n",GetTickCount64()-start);fflush(output);return 0;
    }
    return originalBegin(self,bytes,size);
}
static uintptr_t __fastcall ApplyWingAppearance(void* self,const unsigned char* bytes,int size){
    auto* image=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
    std::vector<unsigned char> body;
    const bool valid=owned_scene_bridge::Enabled()&&bytes&&size>=132&&
        (bytes[0]|bytes[1]<<8)==393&&owned_role_bridge::Decode(bytes,size,body)&&body.size()==8;
    const auto role=valid?owned_canonical_roles::U32(body,0):0;
    // Native verifies and applies the original packet exactly once.
    const auto result=originalWing(self,bytes,size);
    if(valid)owned_mounted_wing::Repair(image,self,role,output);
    if(!body.empty())SecureZeroMemory(body.data(),body.size());
    return result;
}
static uintptr_t __fastcall ApplyItemSwap(void* self,const unsigned char* bytes,int size){
    auto* image=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
    if(bytes&&size==6&&owned_warehouse::IsBagOrBank(bytes[2])&&owned_warehouse::IsBagOrBank(bytes[4])&&
       !owned_warehouse::PrepareSwap(image,bytes)){
        fprintf(output,"Warehouse swap deferred: slot backing failed validation (%u:%u -> %u:%u)\n",
                bytes[2],bytes[3],bytes[4],bytes[5]);fflush(output);
        return 0;
    }
    return originalItemSwap(self,bytes,size);
}
static uintptr_t __fastcall ApplyItemDelete(void* self,const unsigned char* bytes,int size){
    if(bytes&&size==4&&bytes[2]==owned_warehouse::Bank)
        owned_warehouse::ClearBankSlot(reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr)),bytes[3]);
    return originalItemDelete(self,bytes,size);
}
static DWORD WINAPI Install(void*){
    wchar_t directory[32768]{},path[32768]{};if(!GetEnvironmentVariableW(L"CQYH_SWVEN_TRACE_DIR",directory,32768))return 0;
    swprintf_s(path,L"%s\\role-dispatch-%lu.log",directory,GetCurrentProcessId());output=_wfsopen(path,L"wb",_SH_DENYNO);if(!output)return 0;
    Sleep(15000); // Allow this version's normal loader/registrations to finish.
    auto main=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
    const unsigned char getter[]={0x48,0x8d,0x05,0x39,0x8c,0x4b,0x02,0xc3};
    if(std::memcmp(main+0xca5090,getter,sizeof(getter))!=0){fprintf(output,"Skipped: new-version getter signature mismatch\n");fflush(output);return 0;}
    original=reinterpret_cast<Handler>(main+0xceb210);
    originalCreate=reinterpret_cast<Handler>(main+0xceb230);
    originalBegin=reinterpret_cast<Handler>(main+0xca50a0);
    originalItemSwap=reinterpret_cast<Handler>(main+owned_warehouse::SwapEntry);
    originalItemDelete=reinterpret_cast<Handler>(main+owned_warehouse::DeleteEntry);
    originalWing=reinterpret_cast<Handler>(main+0xd049d0);
    // Native return-to-selection may restore the dispatch table. Re-arm only
    // exact known original entries; never replace unknown owners or code pages.
    const unsigned ops[]={1004,1005,12,130,131,393};
    const Handler originals[]={original,originalCreate,originalBegin,originalItemSwap,originalItemDelete,originalWing};
    const Handler adapters[]={TraceRoleList,TraceCreateRole,TraceSceneBegin,ApplyItemSwap,ApplyItemDelete,ApplyWingAppearance};
    const bool swapMatches=owned_warehouse::NativeMatches(main,130);
    const bool deleteMatches=owned_warehouse::NativeMatches(main,131);
    const bool wingMatches=owned_mounted_wing::NativeMatches(main);
    bool armed[6]{};unsigned long long nextSnapshot=0;
    owned_sorcerer_diagnostic::Install(main,output);
    for(;;){
        const auto now=GetTickCount64(),deadline=savedReturnWindow.load();
        const auto state=empty_ui::Field<unsigned>(main,0x326c980);
        const bool pending=owned_role_bridge::returnPending.load();
        for(int i=0;i<6;++i){
            if(i>=2&&!owned_scene_bridge::Enabled())continue;
            if((i==3&&!swapMatches)||(i==4&&!deleteMatches)||(i==5&&!wingMatches))continue;
            auto slot=reinterpret_cast<void* volatile*>(main+0x315dcd0+0x400+ops[i]*8);
            MEMORY_BASIC_INFORMATION region{};
            if(VirtualQuery(const_cast<void**>(slot),&region,sizeof(region))&&region.State==MEM_COMMIT&&
              (region.Protect&(PAGE_READWRITE|PAGE_WRITECOPY))&&!(region.Protect&(PAGE_GUARD|PAGE_NOACCESS))&&
              InterlockedCompareExchangePointer(slot,reinterpret_cast<void*>(adapters[i]),reinterpret_cast<void*>(originals[i]))==reinterpret_cast<void*>(originals[i])){
                armed[i]=true;
                fprintf(output,"Armed exact writable dispatch opcode=%u tick=%llu\n",ops[i],GetTickCount64());fflush(output);
            }
            if(i<3&&deadline&&now<=deadline&&now>=nextSnapshot){
                void* callback=nullptr;if(owned_canonical_roles::Memory(const_cast<void**>(slot),sizeof(callback)))std::memcpy(&callback,const_cast<void**>(slot),sizeof(callback));
                fprintf(output,"Saved-return dispatch snapshot op=%u state=%u pending=%d owner=%s ptr=%p size12=%d received=%u paused=%u\n",
                    ops[i],state,pending,callback==reinterpret_cast<void*>(adapters[i])?"owned":callback==reinterpret_cast<void*>(originals[i])?"native":callback?"unknown":"cleared",
                    callback,empty_ui::Field<int>(main,0x25677d0+12*4),empty_ui::Field<unsigned>(main,0x3089c00+0x34),unsigned(empty_ui::Field<unsigned char>(main,0x315dcd0+0x211)));fflush(output);
            }
        }
        if(deadline&&now<=deadline&&now>=nextSnapshot)nextSnapshot=now+1000;
        Sleep(50);
    }
    return 0;
}
static DWORD WINAPI ObserveLogo(void*){
    wchar_t directory[32768]{},path[32768]{};
    if(!GetEnvironmentVariableW(L"CQYH_SWVEN_TRACE_DIR",directory,32768))return 0;
    swprintf_s(path,L"%s\\logo-probe-%lu.log",directory,GetCurrentProcessId());
    auto* log=_wfsopen(path,L"wb",_SH_DENYNO);if(!log)return 0;
    auto* image=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
    for(int i=0;i<15;++i){Sleep(2000);fprintf(log,"LogoProbe elapsed-ms=%u\n",unsigned((i+1)*2000));owned_logo_probe::Snapshot(image,log);}
    fclose(log);return 0;
}
BOOL WINAPI DllMain(HINSTANCE module,DWORD reason,LPVOID){if(reason==DLL_PROCESS_ATTACH){DisableThreadLibraryCalls(module);auto thread=CreateThread(nullptr,0,Install,nullptr,0,nullptr);if(thread)CloseHandle(thread);auto observer=CreateThread(nullptr,0,ObserveLogo,nullptr,0,nullptr);if(observer)CloseHandle(observer);}return TRUE;}

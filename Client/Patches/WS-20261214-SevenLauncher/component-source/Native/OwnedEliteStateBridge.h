#pragma once

#include "OwnedWingStateBridge.h"
#include <array>
#include <set>
#include <span>

namespace owned_elite_state {
using Bytes=std::span<const unsigned char>;
using owned_canonical_roles::U16;
using owned_canonical_roles::U32;
using owned_scene_begin::U64;
using owned_scene_provider::Read;

constexpr unsigned LuckFeature=389, EliteDelta=743, EliteFull=744, MaxRows=512;
struct View { unsigned opcode{}; Bytes rows{}; };
struct Row {
    unsigned char flag0,flag1;
    unsigned short npc,scene,line;
    unsigned value;
};

inline Row RowAt(Bytes body, size_t offset)
{
    return {body[offset], body[offset+1], static_cast<unsigned short>(U16(body,offset+2)),
            static_cast<unsigned short>(U16(body,offset+4)), static_cast<unsigned short>(U16(body,offset+6)), U32(body,offset+8)};
}

inline bool Parse(Bytes clear,unsigned role,unsigned long long epoch,View& view)
{
    view={};
    if(clear.size()<24||std::memcmp(clear.data(),"OWNELIT1",8)||U16(clear,10)!=clear.size()-24||
       !role||role>=0x10000000u||!epoch||U32(clear,12)!=role||U64(clear,16)!=epoch)return false;
    const unsigned op=U16(clear,8);
    auto rows=clear.subspan(24);
    if(op==LuckFeature){
        if(rows.size()!=4||U32(rows,0)>1)return false;
        view.opcode=op;
        return true;
    }
    if(op==EliteFull){
        if(rows.size()<4)return false;
        const unsigned count=U32(rows,0);
        if(count>MaxRows||rows.size()!=4+size_t(count)*12)return false;
        rows=rows.subspan(4);
    }else if(op!=EliteDelta||rows.size()!=12)return false;

    std::set<unsigned> targets;
    for(size_t at=0;at<rows.size();at+=12){
        const auto row=RowAt(rows,at);
        if(!row.npc||!row.scene||row.line!=1||!targets.insert((unsigned(row.npc)<<16)|row.scene).second)return false;
    }
    view={op,rows};
    return true;
}

inline bool NativeSignatures(unsigned char* image)
{
    using owned_wing_state::Signature;
    return Signature(image,0xad4240,{0x40,0x53,0x48,0x83,0xec,0x30,0x48,0xc7,0x44,0x24,0x20,0xfe,0xff,0xff,0xff})&&
           Signature(image,0xc1db00,{0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8d,0x99,0x88,0x0a,0x00,0x00,0x33,0xd2})&&
           Signature(image,0xc1e740,{0x48,0x8b,0xc4,0x66,0x44,0x89,0x48,0x20,0x55,0x56,0x57,0x41,0x54,0x41,0x55})&&
           Signature(image,0xc1ea10,{0x48,0x8b,0xc4,0x55,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x48,0x8d,0xa8,0x68,0xf8})&&
           Signature(image,0xdf8a70,{0x4c,0x8b,0xd9,0x8b,0x49,0x44,0x4c,0x63,0xd2,0x85,0xc9,0x74,0x49,0x4d,0x8b,0x4b})&&
           Signature(image,0x1117dd0,{0x48,0x83,0xec,0x28,0xe8,0xa7,0xfe,0xff,0xff,0xeb,0x50,0x4c,0x8d,0x05,0x9e,0x80});
}

// A full roster can precede actual arrival. Keep only identities from the
// verified role/epoch, and display them only once arrival commits its map.
struct LocalBossNotices {
    unsigned role{},scene{};
    unsigned long long epoch{};
    bool pending{};
    std::map<unsigned,Row> rows;

    void Select(unsigned id,unsigned long long generation)
    {
        if(role==id&&epoch==generation)return;
        *this={};
        role=id;
        epoch=generation;
    }

    void Update(const View& view)
    {
        if(view.opcode==EliteFull){rows.clear();pending=scene!=0;}
        for(size_t at=0;at<view.rows.size();at+=12){
            const auto row=RowAt(view.rows,at);
            const unsigned key=(unsigned(row.scene)<<16)|row.npc;
            auto old=rows.find(key);
            if(row.flag1>2){
                if(old!=rows.end()){rows.erase(old);if(row.scene==scene)pending=true;}
                continue;
            }
            if(old!=rows.end()&&old->second.flag0==row.flag0&&old->second.flag1==row.flag1&&old->second.value==row.value)continue;
            if(old==rows.end()&&rows.size()>=MaxRows)continue;
            rows.insert_or_assign(key,row);
            if(row.scene==scene)pending=true;
        }
    }

    void Arrive(unsigned map)
    {
        if(map!=scene){scene=map;pending=true;}
    }

    auto First() const { return rows.lower_bound(scene<<16); }
};

inline LocalBossNotices localBossNotices;

struct NativeString {wchar_t* data{};int length{},capacity{};};
static_assert(sizeof(NativeString)==16);

inline bool MinimapSignatures(unsigned char* image)
{
    using owned_wing_state::Signature;
    return Signature(image,0xd28290,{0x4c,0x8b,0xd9,0x8b,0x49,0x44,0x4c,0x63,0xd2,0x85,0xc9,0x74,0x49,0x4d,0x8b,0x4b})&&
           Signature(image,0xc11510,{0x4c,0x8b,0xd9,0x8b,0x49,0x44,0x4c,0x63,0xd2,0x85,0xc9,0x74,0x49,0x4d,0x8b,0x4b})&&
           Signature(image,0xc0de30,{0x48,0x8b,0xc4,0x48,0x89,0x50,0x10,0x55,0x56,0x57,0x41,0x54,0x41,0x55,0x48,0x83})&&
           Signature(image,0xc0e000,{0x48,0x89,0x54,0x24,0x10,0x55,0x53,0x56,0x57,0x41,0x54,0x41,0x55,0x48,0x8d,0x6c})&&
           Signature(image,0xb98e0,{0x40,0x55,0x41,0x55,0x41,0x56,0x48,0x81,0xec,0xb0,0x00,0x00,0x00,0x48,0x8d,0x6c})&&
           Signature(image,0x82190,{0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x74,0x24,0x10,0x57,0x48,0x83,0xec,0x20})&&
           Signature(image,0x821e0,{0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0xd9,0x48,0x8b,0x0d,0x80,0xc1,0x51,0x02});
}

inline bool MinimapTarget(unsigned char* image,void*& minimap,void*& function)
{
    using owned_scene_provider::Lower;
    owned_scene_provider::Registry registry(image);
    if(!registry.Refresh())return false;
    auto pass=registry.BeginReadPass();
    void* parameter=nullptr;
    for(int i=0;i<registry.count;++i){
        auto* object=registry.objects[i];
        if(!registry.Live(object))continue;
        const auto name=Lower(registry.ObjectName(object));
        if(name==L"callupdatebossinfo"&&Lower(registry.Path(object))==L"mmogame.mmouiminimap.callupdatebossinfo")function=object;
        else if(name==L"bossinfo"&&Lower(registry.Path(object))==L"mmogame.mmouiminimap.callupdatebossinfo.bossinfo")parameter=object;
        else if((registry.Get<unsigned>(object,0xc8)&2)&&registry.ClassName(object)==L"MMOUIMinimap"&&
                registry.InstanceOfExact(object,L"MMOGame.MMOUIMinimap")){
            if(minimap)return false;
            minimap=object;
        }
    }
    return minimap&&function&&parameter&&registry.ClassName(function)==L"Function"&&registry.ClassName(parameter)==L"StrProperty"&&
           registry.Readable(function,0x108)&&registry.Get<unsigned short>(function,0xf2)==sizeof(NativeString)&&
           registry.Get<unsigned short>(function,0xf4)==0xffff&&registry.Get<void*>(parameter,0x40)==function&&
           registry.Get<unsigned>(parameter,0x78)==1&&registry.Get<unsigned>(parameter,0x7c)==sizeof(NativeString)&&
           registry.Get<unsigned>(parameter,0x9c)==0;
}

inline bool CopyNativeText(unsigned char* image,const NativeString& source,wchar_t* output,int count)
{
    const bool valid=source.length>1&&source.length<=count&&source.capacity>=source.length&&
                     owned_canonical_roles::Memory(source.data,size_t(source.length)*sizeof(wchar_t))&&source.data[source.length-1]==0;
    if(valid)std::memcpy(output,source.data,size_t(source.length)*sizeof(wchar_t));
    if(source.data)reinterpret_cast<void(__fastcall*)(void*)>(image+0x821e0)(source.data);
    return valid;
}

inline bool FormatBossLine(unsigned char* image,const Row& expected,void* sceneRows,
                           std::span<wchar_t> name,std::span<wchar_t> line)
{
    __try {
        const auto find=reinterpret_cast<void*(__fastcall*)(void*,unsigned)>(image+0xc11510);
        const auto* row=find(sceneRows,expected.npc);
        if(!owned_canonical_roles::Memory(row,0x28)||Read<unsigned short>(row,2)!=expected.npc||
           Read<unsigned short>(row,4)!=expected.scene||Read<unsigned short>(row,6)!=1||
           Read<unsigned char>(row)!=expected.flag0||Read<unsigned char>(row,1)!=expected.flag1||
           Read<unsigned>(row,8)!=expected.value||!Read<void*>(row,0x20))return false;
        using Format=NativeString*(__fastcall*)(const void*,NativeString*);
        NativeString npcName;
        reinterpret_cast<Format>(image+0xc0de30)(row,&npcName);
        CopyNativeText(image,npcName,name.data(),int(name.size()));
        alignas(8) unsigned char withoutDefaultSchedule[0x28];
        if(!expected.flag0&&!expected.value){
            // Show the original unknown-time text. The bundled static schedule
            // belongs to the vendor and is not a result from this server.
            std::memcpy(withoutDefaultSchedule,row,sizeof(withoutDefaultSchedule));
            std::memset(withoutDefaultSchedule+0x20,0,sizeof(void*));
            row=withoutDefaultSchedule;
        }
        NativeString status;
        reinterpret_cast<Format>(image+0xc0e000)(row,&status);
        return CopyNativeText(image,status,line.data(),int(line.size()));
    } __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}

inline bool SetMinimapBossText(unsigned char* image,void* minimap,void* function,const wchar_t* text,int count)
{
    __try {
        NativeString params;
        if(count>1){
            const auto alloc=reinterpret_cast<void*(__fastcall*)(void*,unsigned,unsigned)>(image+0x82190);
            params.data=static_cast<wchar_t*>(alloc(nullptr,unsigned(count*sizeof(wchar_t)),16));
            if(!params.data)return false;
            params.length=params.capacity=count;
            std::memcpy(params.data,text,size_t(count)*sizeof(wchar_t));
        }
        reinterpret_cast<void(__fastcall*)(void*,void*,void*,void*)>(image+0xb98e0)(minimap,function,&params,nullptr);
        if(params.data)reinterpret_cast<void(__fastcall*)(void*)>(image+0x821e0)(params.data);
        return true;
    } __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}

inline std::wstring BossNoticeHtml(const wchar_t* name,const wchar_t* status)
{
    std::wstring text;
    for(;*name;++name){
        switch(*name){
            case L'&': text+=L"&amp;"; break;
            case L'<': text+=L"&lt;"; break;
            case L'>': text+=L"&gt;"; break;
            default: text+=*name; break;
        }
    }
    if(!text.empty())text+=L"　";
    text+=status;
    return text;
}

inline void RefreshMinimapBossNotice(unsigned char* image,FILE* log)
{
    auto& local=localBossNotices;
    if(!local.pending||!local.scene||local.scene>0xffff||!MinimapSignatures(image))return;
    const auto& session=owned_scene_bridge::session;
    if(local.scene!=session.currentMap||local.role!=session.role||local.epoch!=session.epoch||!session.thread||
       GetCurrentThreadId()!=session.thread||Read<unsigned>(image,0x326c980)!=4)return;
    auto* controller=Read<void*>(image,0x3089c00+0x81c);
    auto* pawn=Read<void*>(controller,584);
    if(Read<unsigned>(pawn,2728)!=session.role)return;
    void* minimap=nullptr;
    void* function=nullptr;
    if(!MinimapTarget(image,minimap,function))return;
    std::wstring text;
    unsigned formatted=0;
    auto row=local.First();
    if(row!=local.rows.end()&&row->second.scene==local.scene&&NativeSignatures(image)&&
       owned_canonical_roles::Memory(image+0x309d838,0xb18)&&Read<void*>(image+0x309d838)==image+0x1dd02e0){
        const auto lookup=reinterpret_cast<void*(__fastcall*)(void*,unsigned)>(image+0xd28290);
        auto* sceneRows=lookup(image+0x309d838+0xa88,local.scene);
        if(sceneRows)for(;row!=local.rows.end()&&row->second.scene==local.scene;++row){
            // This compact notice is about living encounters on the actual
            // current line. Future/dead entries remain in the world-map panel.
            if(!row->second.flag0)continue;
            wchar_t name[256]{};
            wchar_t line[1024]{};
            if(!FormatBossLine(image,row->second,sceneRows,name,line))continue;
            const auto html=BossNoticeHtml(name,line);
            if(text.size()+html.size()+4>4096)break;
            if(!text.empty())text+=L"<br>";
            text+=html;
            ++formatted;
        }
    }
    if(SetMinimapBossText(image,minimap,function,text.c_str(),int(text.size()+1))){
        local.pending=false;
        if(log){fprintf(log,"Owned elite minimap: current map=%u rendered=%u role=%u\n",local.scene,formatted,local.role);fflush(log);}
    }
}

inline void MinimapArrival(unsigned char* image,FILE* log)
{
    const auto& session=owned_scene_bridge::session;
    if(!session.role||!session.epoch)return;
    localBossNotices.Select(session.role,session.epoch);
    localBossNotices.Arrive(session.currentMap);
    RefreshMinimapBossNotice(image,log);
}

inline void MinimapReturn(){localBossNotices={};}

inline void RefreshLuckyDisplay(unsigned char* image)
{
    if(!owned_wing_state::Signature(image,0xb98e0,{0x40,0x55,0x41,0x55,0x41,0x56,0x48,0x81,0xec,0xb0,0x00,0x00,0x00,0x48,0x8d,0x6c}))return;
    owned_scene_provider::Registry registry(image);
    if(!registry.Refresh())return;
    auto pass=registry.BeginReadPass();
    void* minimap=nullptr;
    void* function=nullptr;
    void* parameter=nullptr;
    for(int i=0;i<registry.count;++i){
        auto* object=registry.objects[i];
        if(!registry.Live(object))continue;
        auto name=registry.ObjectName(object);
        if(name==L"CallSetLuckyBarVisible"&&registry.Path(object)==L"MMOGame.MMOUIMinimap.CallSetLuckyBarVisible")function=object;
        else if(name==L"Visible"&&registry.Path(object)==L"MMOGame.MMOUIMinimap.CallSetLuckyBarVisible.Visible")parameter=object;
        else if((registry.Get<unsigned>(object,0xc8)&2)&&registry.InstanceOfExact(object,L"MMOGame.MMOUIMinimap")){
            if(minimap)return;
            minimap=object;
        }
    }
    if(!minimap||!function||!parameter||registry.ClassName(function)!=L"Function"||registry.ClassName(parameter)!=L"BoolProperty"||
       !registry.Readable(function,0x108)||registry.Get<unsigned short>(function,0xf2)!=4||
       registry.Get<unsigned short>(function,0xf4)!=0xffff||registry.Get<void*>(parameter,0x40)!=function||
       registry.Get<unsigned>(parameter,0x78)!=1||registry.Get<unsigned>(parameter,0x7c)!=4||registry.Get<unsigned>(parameter,0x9c)!=0)return;
    unsigned visible=1;
    reinterpret_cast<void(__fastcall*)(void*,void*,void*,void*)>(image+0xb98e0)(minimap,function,&visible,nullptr);
}

inline bool EnableLuckyDisplay(unsigned char* image)
{
    using owned_wing_state::Signature;
    size_t featureRva=0;
    if(!Signature(image,0xc0c800,{0x40,0x53,0x48,0x83,0xec,0x30,0x48,0xc7,0x44,0x24,0x20,0xfe,0xff,0xff,0xff})||
       !Signature(image,0x12e4240,{0x48,0x89,0x5c,0x24,0x08,0x57,0x48,0x83,0xec,0x20,0x48,0x83,0xc1,0x10,0x41,0x8b})||
       !Signature(image,0x12e2890,{0x48,0x83,0xec,0x28,0x48,0x83,0xc1,0x10,0xe8,0xc3,0x03,0xb5,0xff,0x48,0x85,0xc0})||
       !owned_wing_state::FeatureManagerBase(image,featureRva)||!owned_canonical_roles::Memory(image+featureRva,0x180,true))return false;
    auto* features=reinterpret_cast<void*(__fastcall*)()>(image+0xc0c800)();
    if(features!=image+featureRva)return false;
    const auto get=reinterpret_cast<int(__fastcall*)(void*,int)>(image+0x12e2890);
    if(!get(features,11)){
        reinterpret_cast<void(__fastcall*)(void*,int,int)>(image+0x12e4240)(features,11,1);
        if(get(features,11))RefreshLuckyDisplay(image);
    }
    return get(features,11)!=0;
}

struct UpdateEvent { void* vtable; float delay; int id; unsigned npc,scene; };
static_assert(sizeof(UpdateEvent)==24&&offsetof(UpdateEvent,id)==12&&offsetof(UpdateEvent,scene)==20);

inline bool Apply(unsigned char* image,const View& view,unsigned& applied,unsigned& missing)
{
    __try {
        if(view.opcode==LuckFeature)return EnableLuckyDisplay(image);
        if(!NativeSignatures(image)||!owned_canonical_roles::Memory(image+0x309d838,0xb18,true))return false;
        auto* manager=reinterpret_cast<unsigned char*(__fastcall*)()>(image+0xad4240)();
        if(manager!=image+0x309d838||Read<void*>(manager)!=image+0x1dd02e0)return false;
        const auto find=reinterpret_cast<void*(__fastcall*)(void*,unsigned)>(image+0xdf8a70);
        const auto set=reinterpret_cast<int(__fastcall*)(void*,unsigned short,unsigned short,unsigned short,unsigned char,unsigned char,unsigned)>(image+0xc1e740);
        if(view.opcode==EliteFull)reinterpret_cast<void(__fastcall*)(void*)>(image+0xc1db00)(manager);
        for(size_t at=0;at<view.rows.size();at+=12){
            const auto row=RowAt(view.rows,at);
            if(!find(manager+0xad0,(unsigned(row.npc)<<16)|row.scene)||
               !set(manager,row.npc,row.scene,row.line,row.flag0,row.flag1,row.value)){
                ++missing;
                continue;
            }
            ++applied;
            if(view.opcode==EliteDelta){
                // Same synchronous event ABI as the real update handler.
                UpdateEvent event{image+0x1df47e0,0.0f,0x1ee,row.npc,row.scene};
                reinterpret_cast<void(__fastcall*)(UpdateEvent*)>(image+0x1117dd0)(&event);
            }
        }
        if(view.opcode==EliteFull)reinterpret_cast<void(__fastcall*)(void*)>(image+0xc1ea10)(manager);
        return true;
    } __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}

inline bool Handle(unsigned char* image,void* self,Bytes clear,FILE* log)
{
    if(clear.size()<8||std::memcmp(clear.data(),"OWNELIT1",8))return false;
    auto reject=[&](const char* why){if(log){fprintf(log,"Owned elite/lucky state rejected: %s\n",why);fflush(log);}return true;};
    const auto& session=owned_scene_bridge::session;
    if(!image||image!=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr))||self!=image+0x315dcd0||
       !owned_scene_bridge::Enabled()||!session.provider||!session.adapter||!session.thread||GetCurrentThreadId()!=session.thread)
        return reject("owned scene/thread");
    const auto state=Read<unsigned>(image,0x326c980);
    if(state!=3&&state!=4)return reject("scene state");
    View view;
    if(!Parse(clear,session.role,session.epoch,view))return reject("packet/selected role/epoch");
    if(!owned_role_bridge::ModuleIdentity(image,"084cece9319d45d5dcd9702c79d7c78dc922c0ade300c965ed1b32b5d058d26e","c0c1e4921f7f7a2e5bfcc83c10d2749717bdc6126433cd9ef3061a2dd98b84c5"))
        return reject("module identity");
    auto* controller=Read<void*>(image,0x3089c00+0x81c);
    auto* pawn=Read<void*>(controller,584);
    if(Read<unsigned>(pawn,2728)!=session.role)return reject("current pawn role changed");
    unsigned applied=0,missing=0;
    const bool ok=Apply(image,view,applied,missing);
    if(ok){
        localBossNotices.Select(session.role,session.epoch);
        if(view.opcode!=LuckFeature)localBossNotices.Update(view);
        RefreshMinimapBossNotice(image,log);
    }
    if(log){fprintf(log,"Owned elite/lucky state native op=%u applied=%d rows=%u missingStatic=%u role=%u\n",view.opcode,ok,applied,missing,session.role);fflush(log);}
    return true;
}
}

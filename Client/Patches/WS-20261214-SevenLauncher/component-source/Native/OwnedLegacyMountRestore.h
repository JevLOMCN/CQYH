#pragma once

#include "OwnedLegacyMountTrace.h"

namespace owned_legacy_mount_restore {

struct Entry {
    int id;
    const wchar_t* avatarName;
    const wchar_t* avatarPath;
    const wchar_t* aliasPath;
    const wchar_t* meshPath;
    const wchar_t* meshPathLower;
};

inline constexpr Entry entries[]{
    {56,L"avatardata_mount_surfboard_01",L"MountAD_C_01.AvatarData_Mount_Surfboard_01",
        L"WSLegacyMountData.AvatarData_Mount_Surfboard_01",
        L"Mou_Surfboard_01.mou_surfboard_01",L"mou_surfboard_01.mou_surfboard_01"},
    {57,L"avatardata_elephant_02",L"MountAD_C_01.AvatarData_Elephant_02",
        L"WSLegacyMountData.AvatarData_Elephant_02",
        L"Mou_Elephant_01.Mou_Elephant_02",L"mou_elephant_01.mou_elephant_02"}
};

inline bool WritablePointer(void* address)
{
    MEMORY_BASIC_INFORMATION info{};
    if(!address||!VirtualQuery(address,&info,sizeof(info))||info.State!=MEM_COMMIT||
       (info.Protect&(PAGE_GUARD|PAGE_NOACCESS)))return false;
    if(!(info.Protect&(PAGE_READWRITE|PAGE_WRITECOPY)))return false;
    return reinterpret_cast<std::uintptr_t>(address)+sizeof(void*)<=
           reinterpret_cast<std::uintptr_t>(info.BaseAddress)+info.RegionSize;
}

inline void TryRepair(unsigned char* image,DWORD sceneThread,FILE* log)
{
    static bool checked=false;
    if(checked||!log||sceneThread!=GetCurrentThreadId())return;
    constexpr std::array<unsigned char,16> loader{
        0x4c,0x8b,0xdc,0x4d,0x89,0x4b,0x20,0x4d,0x89,0x43,0x18,0x49,0x89,0x53,0x10,0x49};
    constexpr std::array<unsigned char,15> mountListRead{
        0x4c,0x8b,0xa1,0x10,0x06,0x00,0x00,0x41,0x8b,0x84,0x24,0x98,0x02,0x00,0x00};
    constexpr std::array<unsigned char,7> singletonRead{0x48,0x8b,0x05,0xe5,0xc7,0x13,0x02};
    const auto matches=[&](std::size_t rva,const auto& signature) {
        return owned_canonical_roles::Memory(image+rva,signature.size())&&
               std::memcmp(image+rva,signature.data(),signature.size())==0;
    };
    if(!matches(0x1186f0,loader)||!matches(0x126ead1,mountListRead)||!matches(0x1130664,singletonRead))return;

    using owned_scene_provider::Read;
    using owned_scene_provider::Lower;
    owned_scene_provider::Registry objects(image);
    auto pass=objects.BeginReadPass();
    if(!objects.Refresh())return;
    auto* manager=Read<void*>(image,0x326ce50);
    if(!objects.InstanceOfExact(manager,L"MMOGame.GamePlayDataManager") ||
       Lower(objects.Path(manager))!=L"gameplaydata.gameplaydata")return;
    auto* controller=Read<void*>(image,0x3089c00+0x81c);
    auto* actor=Read<void*>(controller,0x248);
    if(Read<void*>(actor,0x610)!=manager)return;
    const int count=objects.Get<int>(manager,0x298),capacity=objects.Get<int>(manager,0x29c);
    auto* data=objects.Get<unsigned char*>(manager,0x290);
    if(count<1||count>256||capacity<count||!objects.Readable(data,size_t(count)*16))return;

    std::array<unsigned char*,2> rows{};
    bool healthyControl=false;
    for(int i=0;i<count;++i) {
        auto* row=data+i*16;
        const int id=objects.Get<int>(row,0);
        if(id==54)healthyControl=Lower(objects.Path(objects.Get<void*>(row,8)))==L"mountad_c_01.avatardata_whitetiger_01";
        for(size_t j=0;j<std::size(entries);++j) if(id==entries[j].id) {
            if(rows[j])return;
            rows[j]=row;
        }
    }
    if(!healthyControl||!rows[0]||!rows[1])return;
    checked=true;

    void *avatarClass=nullptr,*meshClass=nullptr,*meshField=nullptr,*animField=nullptr;
    for(int i=0;i<objects.count;++i) {
        auto* object=objects.objects[i];
        const auto name=Lower(objects.ObjectName(object));
        if(name!=L"avatardata"&&name!=L"skeletalmesh"&&name!=L"animationtree")continue;
        const auto path=Lower(objects.Path(object));
        if(path==L"mmogame.avatardata"&&objects.ClassName(object)==L"Class")avatarClass=object;
        else if(path==L"engine.skeletalmesh"&&objects.ClassName(object)==L"Class")meshClass=object;
        else if(path==L"mmogame.avatardata.skeletalmesh")meshField=object;
        else if(path==L"mmogame.avatardata.animationtree")animField=object;
        if(avatarClass&&meshClass&&meshField&&animField)break;
    }
    const int meshAt=owned_legacy_mount_trace::ReflectOffset(objects,meshField,L"ObjectProperty",8);
    const int animAt=owned_legacy_mount_trace::ReflectOffset(objects,animField,L"ObjectProperty",8);
    if(!avatarClass||!meshClass||meshAt<0||animAt<0)return;

    // Use the same native object loader ABI and flags as GamePlayDataManager.
    // A resolved or unexpected mapping is never overwritten. Only repair a
    // missing reference, and then only for the actual original packaged object.
    using Load=void*(__fastcall*)(void*,void*,const wchar_t*,const wchar_t*,unsigned,void*,int);
    const auto load=reinterpret_cast<Load>(image+0x1186f0);
    for(size_t j=0;j<std::size(entries);++j) {
        const auto& expected=entries[j];
        auto* row=rows[j];
        auto* current=objects.Get<void*>(row,8);
        auto* avatar=current;
        if(!avatar) {
            avatar=load(avatarClass,nullptr,expected.avatarPath,nullptr,0x2002,nullptr,1);
            if(!avatar)avatar=load(avatarClass,nullptr,expected.aliasPath,nullptr,0x2002,nullptr,1);
        }
        if(!objects.Refresh()||!objects.InstanceOfExact(avatar,L"MMOGame.AvatarData")||
           Lower(objects.ObjectName(avatar))!=expected.avatarName)continue;
        const auto avatarPath=Lower(objects.Path(avatar));
        if(avatarPath!=Lower(expected.avatarPath)&&avatarPath!=Lower(expected.aliasPath))continue;
        if(!objects.InstanceOfExact(objects.Get<void*>(avatar,animAt),L"Engine.AnimTree"))continue;
        auto* mesh=objects.Get<void*>(avatar,meshAt);
        const bool missingMesh=mesh==nullptr;
        if(missingMesh)mesh=load(meshClass,nullptr,expected.meshPath,nullptr,0x2002,nullptr,1);
        if(!objects.Refresh()||!objects.InstanceOfExact(mesh,L"Engine.SkeletalMesh")||
           Lower(objects.Path(mesh))!=expected.meshPathLower)continue;
        // Loading another package can advance the object registry. Revalidate
        // the same data and pin the array/field against intervening replacement.
        if(Read<void*>(image,0x326ce50)!=manager||Read<void*>(actor,0x610)!=manager||
           objects.Get<void*>(manager,0x290)!=data||
           objects.Get<int>(manager,0x298)!=count||objects.Get<int>(row,0)!=expected.id||
           objects.Get<void*>(row,8)!=current||!objects.Live(avatar))continue;
        if(!current&&!WritablePointer(row+8))continue;
        if(missingMesh) {
            auto* field=static_cast<unsigned char*>(avatar)+meshAt;
            if(!WritablePointer(field)||objects.Get<void*>(avatar,meshAt))continue;
            std::memcpy(field,&mesh,sizeof(mesh));
        }
        if(!current) {
            std::memcpy(row+8,&avatar,sizeof(avatar));
        }
        if(!current||missingMesh)
            std::fprintf(log,"Legacy mount restored by native object loader: id=%d avatar=%d skeletal=%d\n",
                         expected.id,current==nullptr,missingMesh);
    }
    std::fflush(log);
}

}

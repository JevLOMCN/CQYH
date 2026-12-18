#pragma once

#include "SceneBoundaryProvider.h"
#include <array>

namespace owned_legacy_mount_trace {

inline unsigned ImageCodeRva(const unsigned char* image,void* target)
{
    const auto base=reinterpret_cast<std::uintptr_t>(image),address=reinterpret_cast<std::uintptr_t>(target);
    if(address<base || address-base<0x1000 || address-base>=0x1931000) return 0;
    MEMORY_BASIC_INFORMATION memory{};
    if(!VirtualQuery(target,&memory,sizeof(memory)) || memory.State!=MEM_COMMIT || memory.AllocationBase!=image ||
       !(memory.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY))) return 0;
    return static_cast<unsigned>(address-base);
}

inline void InspectMountedActor(unsigned char* image,DWORD sceneThread,unsigned ownedRole,FILE* log)
{
    if(!ownedRole||!log||sceneThread!=GetCurrentThreadId()) return;
    using owned_scene_provider::Read;
    constexpr unsigned char mountDispatch[]{0xff,0x90,0x88,0x02,0x00,0x00};
    constexpr unsigned char actorDispatch[]{0xff,0x90,0x40,0x0c,0x00,0x00};
    if(!owned_canonical_roles::Memory(image+0x126ebcb,sizeof(mountDispatch))||
       std::memcmp(image+0x126ebcb,mountDispatch,sizeof(mountDispatch))||
       !owned_canonical_roles::Memory(image+0x126ef5b,sizeof(actorDispatch))||
       std::memcmp(image+0x126ef5b,actorDispatch,sizeof(actorDispatch))) return;

    auto* controller=Read<void*>(image,0x3089c00+0x81c);
    auto* actor=Read<void*>(controller,0x248);
    if(!actor||Read<unsigned>(actor,0xaa8)!=ownedRole) return;
    auto* mount=Read<void*>(actor,0x990);
    auto* attributes=Read<void*>(actor,0x660);
    const int mountId=Read<int>(attributes,0x240);
    if(mountId<=0 || mountId>255 || !mount) return;
    const unsigned adjust=ImageCodeRva(image,Read<void*>(Read<void*>(mount),0x288));
    const unsigned rebuild=ImageCodeRva(image,Read<void*>(Read<void*>(actor),0xc40));
    static std::array<std::array<unsigned,3>,8> observed{};
    static unsigned count=0;
    const std::array<unsigned,3> row{static_cast<unsigned>(mountId),adjust,rebuild};
    if(!adjust||!rebuild||count>=observed.size()||
       std::find(observed.begin(),observed.begin()+count,row)!=observed.begin()+count) return;
    observed[count++]=row;
    auto* skelComponent=Read<void*>(mount,0x60);
    std::fprintf(log,"Mounted actor trace: mount=%d adjust-RVA=0x%X actor-c40-RVA=0x%X skeletal-component=%d\n",
                 mountId,adjust,rebuild,skelComponent!=nullptr);
    std::fflush(log);
}

inline int ReflectOffset(owned_scene_provider::Registry& objects, void* field,
                         std::wstring_view type, int bytes)
{
    if (!field || objects.ClassName(field) != type || objects.Get<int>(field,0x78) != 1 ||
        objects.Get<int>(field,0x7c) != bytes)
        return -1;
    const int offset=objects.Get<int>(field,0x9c);
    return offset>=0 && offset<0x4000 ? offset : -1;
}

inline void Inspect(unsigned char* image, DWORD sceneThread, FILE* log)
{
    static bool succeeded=false;
    if (succeeded || !log || sceneThread != GetCurrentThreadId()) return;
    constexpr std::array<unsigned char,15> singletonSignature{
        0x57,0x48,0x83,0xec,0x60,0x48,0xc7,0x44,0x24,0x40,0xfe,0xff,0xff,0xff,0x48};
    constexpr std::array<unsigned char,7> cacheReference{0x48,0x8b,0x05,0xe5,0xc7,0x13,0x02};
    constexpr std::array<unsigned char,15> mountedLayout{
        0x4c,0x8b,0xa1,0x10,0x06,0x00,0x00,0x41,0x8b,0x84,0x24,0x98,0x02,0x00,0x00};
    using owned_scene_provider::Read;
    if (!owned_canonical_roles::Memory(image+0x1130650,singletonSignature.size()) ||
        std::memcmp(image+0x1130650,singletonSignature.data(),singletonSignature.size()) ||
        !owned_canonical_roles::Memory(image+0x1130664,cacheReference.size()) ||
        std::memcmp(image+0x1130664,cacheReference.data(),cacheReference.size()) ||
        !owned_canonical_roles::Memory(image+0x126ead1,mountedLayout.size()) ||
        std::memcmp(image+0x126ead1,mountedLayout.data(),mountedLayout.size())) return;

    owned_scene_provider::Registry objects(image);
    const auto pass=objects.BeginReadPass();
    if (!objects.Refresh()) return;
    auto* manager=Read<void*>(image,0x326ce50);
    if (!objects.InstanceOfExact(manager,L"MMOGame.GamePlayDataManager") ||
        owned_scene_provider::Lower(objects.Path(manager))!=L"gameplaydata.gameplaydata") {
        std::fprintf(log,"Legacy mount asset trace: normal GamePlayData singleton not available\n");
        std::fflush(log);
        return;
    }
    auto* controller=Read<void*>(image,0x3089c00+0x81c);
    auto* actor=Read<void*>(controller,0x248);
    auto* actorManager=Read<void*>(actor,0x610);
    std::fprintf(log,"Legacy mount asset trace: active actor manager equals singleton=%d\n",actorManager==manager);
    if(objects.InstanceOfExact(actorManager,L"MMOGame.GamePlayDataManager"))manager=actorManager;
    succeeded=true;

    void *mesh=nullptr,*animation=nullptr,*scale=nullptr;
    for (int i=0;i<objects.count;++i) {
        auto* object=objects.objects[i];
        const auto name=owned_scene_provider::Lower(objects.ObjectName(object));
        if(name!=L"skeletalmesh"&&name!=L"animationtree"&&name!=L"avatardrawscale")continue;
        const auto path=owned_scene_provider::Lower(objects.Path(object));
        if(path==L"mmogame.avatardata.skeletalmesh")mesh=object;
        else if(path==L"mmogame.avatardata.animationtree")animation=object;
        else if(path==L"mmogame.avatardata.avatardrawscale")scale=object;
        if(mesh&&animation&&scale)break;
    }
    const int meshAt=ReflectOffset(objects,mesh,L"ObjectProperty",8);
    const int animationAt=ReflectOffset(objects,animation,L"ObjectProperty",8);
    const int scaleAt=ReflectOffset(objects,scale,L"FloatProperty",4);
    // Native SetMount reads the exact manager field and matches ID at 0,
    // packed type at 4 and the AvatarData reference at 8 in 16-byte rows.
    constexpr int listAt=0x290,stride=16,idAt=0,typeAt=4,avatarAt=8;

    auto* data=objects.Get<const unsigned char*>(manager,listAt);
    const int count=objects.Get<int>(manager,listAt+8),capacity=objects.Get<int>(manager,listAt+12);
    if(count<1||count>256||capacity<count||!objects.Readable(data,size_t(count)*stride)) return;
    for(const int id:{54,56,57}) {
        bool found=false;
        for(int i=0;i<count;++i) {
            const auto* row=data+i*stride;
            if(objects.Get<int>(row,idAt)!=id)continue;
            auto* link=objects.Get<void*>(row,avatarAt);
            const bool valid=objects.InstanceOfExact(link,L"MMOGame.AvatarData");
            auto* component=valid&&meshAt>=0?objects.Get<void*>(link,meshAt):nullptr;
            auto* tree=valid&&animationAt>=0?objects.Get<void*>(link,animationAt):nullptr;
            const auto asset=objects.Path(link), skeletal=objects.Path(component), animTree=objects.Path(tree);
            std::fprintf(log,"Legacy mount asset trace: id=%d type=%u avatar=%ls mesh=%ls animation=%ls scale=%.3f\n",id,
                         unsigned(objects.Get<unsigned char>(row,typeAt)),asset.c_str(),skeletal.c_str(),animTree.c_str(),
                         valid&&scaleAt>=0 ? double(objects.Get<float>(link,scaleAt)) : 0.0);
            found=true;
        }
        if(!found)std::fprintf(log,"Legacy mount asset trace: id=%d missing in loaded MountList\n",id);
    }
    std::fflush(log);
}

}

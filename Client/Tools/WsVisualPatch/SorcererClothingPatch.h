// Shipping UEquip::Init only dispatches professions0..5; its class schema also
// lacks YS properties. Load original authored EquipMesh paths extracted from the
// exact shipped/original1.05 packages; never borrow another profession's meshes.
#include "YsAppearanceManifest.h"
using SorcererEquipInitFn=void(__fastcall*)(void*,unsigned char,unsigned char,int);
SorcererEquipInitFn g_sorcererEquipInit{};
struct YsEquipPlan{void* appearance{};void* meshes[33]{};int count{};const wchar_t* source{};const char* stage="begin";int stringCount{},stringCapacity{},meshIndex=-1;bool cachedMeshClass{};unsigned exceptionCode{};};
const ws::visual::YsAppearanceEntry* FindYsAppearance(const wchar_t* value,int gender){
    if(!value)return nullptr;
    auto start=wcschr(value,L'\'');if(start)++start;else{start=wcschr(value,L' ');start=start?start+1:value;}
    wchar_t name[256]{};std::size_t n=0;while(start[n]&&start[n]!=L'\''&&n<255){name[n]=start[n];++n;}
    if(start[n]&&start[n]!=L'\'')return nullptr;
    for(const auto& e:ws::visual::kYsAppearances)if(e.gender==gender&&_wcsicmp(e.appearance,name)==0)return &e;
    return nullptr;
}
bool SorcererEquipPlan(void* self,unsigned char gender,int advanced,YsEquipPlan* plan){
    __try{
        plan->stage="appearance_getter";
        using GetFn=void*(__fastcall*)(void*);
        auto appearance=reinterpret_cast<GetFn>(g_base+0xdae8b0)(self);std::size_t stringOffset=0x220;
        if(advanced)if(auto special=reinterpret_cast<GetFn>(g_base+0xdae970)(self)){appearance=special;stringOffset=0x238;}
        if(!appearance){plan->stage="appearance_null";return false;}
        plan->stage="manifest_object";
        const ws::visual::YsAppearanceEntry* entry=nullptr;
        for(const auto& candidate:ws::visual::kYsAppearances)if(candidate.gender==gender&&g_find(nullptr,nullptr,candidate.appearance,0)==appearance){entry=&candidate;break;}
        if(!entry||entry->count<1||entry->count>33)return false;
        plan->source=entry->appearance;plan->stage="mesh_class";
        // Resolve the already loaded UClass by identity, like the existing
        // dll1 preview loader. Do not depend on a cold inline StaticClass cache.
        auto meshClass=g_find(nullptr,nullptr,L"MMOGame.EquipMesh",0);plan->cachedMeshClass=meshClass!=nullptr;
        if(!meshClass)return false;
        using Load=void*(__fastcall*)(void*,void*,const wchar_t*,const wchar_t*,unsigned,void*,int);
        using Cast=void*(__fastcall*)(void*);using PostLoad=void(__fastcall*)(void*);
        for(int i=0;i<entry->count;++i){
            plan->meshIndex=i;plan->stage="mesh_load";
            const auto separator=wcsrchr(entry->meshes[i],L'.');if(!separator||!separator[1]){plan->stage="mesh_leaf";return false;}
            // The parent is an EquipAppearence UObject, not a package group.
            // ResolveName(create=true) must receive that exact outer plus leaf.
            auto object=reinterpret_cast<Load>(g_base+0x128410)(meshClass,appearance,separator+1,nullptr,0x2002,nullptr,1);
            if(object&&Field<void*>(object,0x40)!=appearance){plan->stage="mesh_outer_mismatch";return false;}
            plan->stage=object?"mesh_cast":"mesh_load_null";
            object=object?reinterpret_cast<Cast>(g_base+0xdadec0)(object):nullptr;
            if(!object)return false;
            plan->stage="mesh_postload";reinterpret_cast<PostLoad>(g_base+0x10b320)(object);
            plan->meshes[plan->count++]=object;
        }
        plan->appearance=appearance;plan->source=entry->appearance;plan->stage="ready";return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){plan->exceptionCode=GetExceptionCode();return false;}
}
void __fastcall SorcererEquipInitHook(void* self,unsigned char profession,unsigned char gender,int advanced){
    // All six original professions, invalid sex and unconfigured authored targets
    // stay entirely on the original function. Never borrow another profession mesh.
    if(profession!=6||(gender!=1&&gender!=2)){g_sorcererEquipInit(self,profession,gender,advanced);return;}
    g_sorcererEquipInit(self,profession,gender,advanced);
    YsEquipPlan plan{};const bool ready=SorcererEquipPlan(self,gender,advanced,&plan);
    if(!ready){static LONG budget=24;if(InterlockedDecrement(&budget)>=0){char text[300]{};sprintf_s(text,"sorcerer clothing v3 fallback item=%d stage=%s sex=%u advanced=%d stringCount=%d stringCapacity=%d cachedMeshClass=%d meshIndex=%d source=%ls exception=%08X",Field<int>(self,0x70),plan.stage,unsigned(gender),advanced,plan.stringCount,plan.stringCapacity,plan.cachedMeshClass?1:0,plan.meshIndex,plan.source?plan.source:L"-",plan.exceptionCode);Log(text);}return;}
    using Construct=void*(__fastcall*)(void*,void*,std::uint64_t,std::uint64_t,void*,void*,void*,void*,void*);
    using Realloc=void*(__fastcall*)(void*,int,int);
    void* clones[33]{};
    for(int i=0;i<plan.count;++i){
        clones[i]=reinterpret_cast<Construct>(g_base+0x126090)(Field<void*>(plan.meshes[i],0x50),self,0,0,plan.meshes[i],Field<void*>(g_base,0x256bcc8),nullptr,nullptr,nullptr);
        if(!clones[i])return;
    }
    auto list=static_cast<unsigned char*>(self)+0x248;
    auto old=Field<void*>(list,0);int capacity=Field<int>(list,12);
    auto storage=capacity>=plan.count?old:reinterpret_cast<Realloc>(g_base+0x84310)(old,plan.count*sizeof(void*),16);
    if(!storage)return;
    memcpy(storage,clones,plan.count*sizeof(void*));memcpy(list,&storage,sizeof(storage));memcpy(list+8,&plan.count,sizeof(plan.count));
    if(capacity<plan.count)memcpy(list+12,&plan.count,sizeof(plan.count));
    static LONG budget=32;if(InterlockedDecrement(&budget)>=0){char line[160]{};sprintf_s(line,"sorcerer clothing v3: authored YS item=%d sex=%u source=%ls meshes=%d advanced=%d",Field<int>(self,0x70),unsigned(gender),plan.source,plan.count,advanced);Log(line);}
}

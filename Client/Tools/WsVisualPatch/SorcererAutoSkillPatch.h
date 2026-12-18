#pragma once
// Shipping's six existing professions share the same native automatic-skill
// executor. InitPlayerClassX omits profession 6, leaving that executor unreachable.
// Build the same engine-owned generic context; native UI flags, aura flags,
// cooldowns, mana checks and the existing automatic/manual guards remain in use.
using SorcererAttackInitFn=void(__fastcall*)(void*);
SorcererAttackInitFn g_sorcererAttackInit{};
using SorcererAutoUseFn=int(__fastcall*)(void*,void*);
SorcererAutoUseFn g_sorcererAutoUse{};
void (*g_sorcererAutoUseTrace)(void*,void*,int){};
bool (*g_autoUseAdmission)(void*,void*){};
int __fastcall SorcererAutoUseHook(void* self,void* config){
    if(ws::visual::SuppressAutomaticSkill(ws::visual::AutoSkillSource::Buff,ReadAutoSkillGuard()))return 0;
    if(g_autoUseAdmission&&!g_autoUseAdmission(self,config))return 0;
    NativeAutomaticScope scope;auto result=g_sorcererAutoUse(self,config);
    if(g_sorcererAutoUseTrace)g_sorcererAutoUseTrace(self,config,result);
    return result;
}
bool PrepareSorcererAutoUseTrace(){
    const unsigned char code[]={0x48,0x8b,0xc4,0x48,0x89,0x50,0x10,0x55,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57};
    if(!SignatureAt(0x11c3270,code,sizeof(code))){Log("sorcerer auto use trace unavailable: native signature differs");return false;}
    g_sorcererAutoUse=reinterpret_cast<SorcererAutoUseFn>(g_base+0x11c3270);return true;
}
LONG AttachSorcererAutoUseTrace(){
    return DetourAttach(reinterpret_cast<PVOID*>(&g_sorcererAutoUse),reinterpret_cast<PVOID>(SorcererAutoUseHook));
}
void __fastcall SorcererAttackInitHook(void* self){
    g_sorcererAttackInit(self);
    if(self!=g_base+0x308c950||Field<void*>(self,8))return;
    auto owner=NormalSpellOwner(self);
    if(!owner||NormalSpellClass(owner)!=6)return;
    using AllocFn=void*(__fastcall*)(std::size_t,unsigned);
    using ConstructorFn=void*(__fastcall*)(void*);
    auto context=reinterpret_cast<AllocFn>(g_base+0x842d0)(0xc0,16);
    if(!context){Log("sorcerer automatic skills unavailable: engine allocation failed");return;}
    reinterpret_cast<ConstructorFn>(g_base+0x11c12c0)(context);
    auto table=g_base+0x1f33eb0;
    memcpy(context,&table,sizeof(table));
    memcpy(static_cast<unsigned char*>(self)+8,&context,sizeof(context));
    // Same final virtual Init call as the original six-way initializer.
    using InitFn=void(__fastcall*)(void*);
    reinterpret_cast<InitFn>(Field<void*>(table,0x10))(context);
    Log("sorcerer automatic skills: native generic context initialized; UI selection retained");
}
bool PrepareSorcererAutoSkillPatch(){
    const unsigned char init[]={0x40,0x57,0x48,0x83,0xec,0x30};
    const unsigned char ctor[]={0x40,0x53,0x48,0x83,0xec,0x30};
    const unsigned char ceiling[]={0x83,0xf8,0x05,0x0f,0x87,0x50,0x01,0,0};
    if(!SignatureAt(0x11c2600,init,sizeof(init))||!SignatureAt(0x11c12c0,ctor,sizeof(ctor))
        ||!SignatureAt(0x11c267d,ceiling,sizeof(ceiling))
        ||Field<void*>(g_base+0x1f33eb0,0x28)!=g_base+0x11c46e0
        ||Field<void*>(g_base+0x1f33eb0,0x30)!=g_base+0x11c3270
        ||Field<void*>(g_base+0x1f33eb0,0x10)!=g_base+0x4e3060){
        Log("sorcerer automatic skills rejected: pinned native initializer/context differs");return false;
    }
    g_sorcererAttackInit=reinterpret_cast<SorcererAttackInitFn>(g_base+0x11c2600);return true;
}
LONG AttachSorcererAutoSkillPatch(){
    return DetourAttach(reinterpret_cast<PVOID*>(&g_sorcererAttackInit),reinterpret_cast<PVOID>(SorcererAttackInitHook));
}

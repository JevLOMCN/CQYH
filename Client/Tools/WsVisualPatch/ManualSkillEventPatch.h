#pragma once
// Shipping's script CallFunction calls ProcessInternal directly (C27DB).
// ProcessEvent calls Function.Func (C2B67). Both converge at BBFC0.
// Filter by the exact loaded UFunction before inspecting any script locals.
using ManualScriptInternalFn=void(__fastcall*)(void*,void*,void*);
ManualScriptInternalFn g_manualScriptInternal{};
void* g_manualAbilityEvent{};
struct ManualEventProperty { int offset{}; unsigned mask{}; };
ManualEventProperty g_manualEventProperties[7]{};
unsigned g_manualEventSize{};
bool g_manualEventRejected{};

bool ResolveManualSkillEvent() {
    if(g_manualAbilityEvent)return true;
    if(g_manualEventRejected||!g_find)return false;
    auto fn=g_find(nullptr,nullptr,L"MMOGame.MMOPlayerController.AddCmdUseAbility",0);
    if(!fn)return false; // Package can still be loading.
    const auto size=Field<unsigned short>(fn,0xf2);
    if(!Readable(fn,0x108)||size<32||size>128||Field<unsigned char>(fn,0xf1)!=7
        ||Field<unsigned short>(fn,0xe4)!=0||Field<void*>(fn,0x100)!=g_base+0xbbfc0) {
        g_manualEventRejected=true;Log("manual script event rejected: function ABI mismatch");return false;
    }
    const wchar_t* names[]={L"InAbility",L"target",L"Point",L"bPopFrontCmd",L"TemplateID",L"targetActorType",L"bPrimAttackDynamicAbility"};
    const unsigned widths[]={8,8,12,4,4,4,4};
    for(unsigned i=0;i<7;++i) {
        wchar_t path[180]{};swprintf_s(path,L"MMOGame.MMOPlayerController.AddCmdUseAbility.%s",names[i]);
        auto prop=g_find(nullptr,nullptr,path,0);
        const int offset=Field<int>(prop,0x9c);
        if(!Readable(prop,0xbc)||Field<void*>(prop,0x40)!=fn||offset<0
            ||unsigned(offset)+widths[i]>size||Field<int>(prop,0x78)!=1
            ||Field<int>(prop,0x7c)!=int(widths[i])
            ||(Field<std::uint64_t>(prop,0x80)&0x580)!=0x80) {
            g_manualEventRejected=true;Log("manual script event rejected: parameter metadata mismatch");return false;
        }
        const unsigned mask=(i==3||i==6)?Field<unsigned>(prop,0xb8):0;
        if((i==3||i==6)&&(!mask||(mask&(mask-1)))) {
            g_manualEventRejected=true;Log("manual script event rejected: bool metadata mismatch");return false;
        }
        g_manualEventProperties[i]={offset,mask};
    }
    g_manualEventSize=size;g_manualAbilityEvent=fn;
    char line[240]{};sprintf_s(line,"manual script event resolved: size=%u offsets=%d,%d,%d,%d,%d,%d,%d masks=%u,%u",size,
        g_manualEventProperties[0].offset,g_manualEventProperties[1].offset,g_manualEventProperties[2].offset,
        g_manualEventProperties[3].offset,g_manualEventProperties[4].offset,g_manualEventProperties[5].offset,
        g_manualEventProperties[6].offset,g_manualEventProperties[3].mask,g_manualEventProperties[6].mask);Log(line);
    return true;
}
template<class T>T ManualEventValue(const void* locals,unsigned index) {
    return Field<T>(locals,g_manualEventProperties[index].offset);
}
void ReplayManualScriptEvent(void* self,void* ability,void* target,const AutoPriorityVector& point,
    int replace,int templateID,PriorityScriptArguments extra) {
    if(!g_manualAbilityEvent)return;
    unsigned char params[128]{};
    auto put=[&](unsigned index,const auto& value){memcpy(params+g_manualEventProperties[index].offset,&value,sizeof(value));};
    put(0,ability);put(1,target);put(2,point);
    const unsigned replaceBits=replace?g_manualEventProperties[3].mask:0;
    const unsigned dynamicBits=extra.primaryDynamic?g_manualEventProperties[6].mask:0;
    put(3,replaceBits);put(4,templateID);put(5,extra.targetActorType);put(6,dynamicBits);
    using EventFn=void(__fastcall*)(void*,void*,void*,void*);
    auto method=Field<void*>(Field<void*>(self,0),0x220);
    if(!InImage(method))return;
    const bool previous=g_priorityReplay;g_priorityReplay=true;
    reinterpret_cast<EventFn>(method)(self,g_manualAbilityEvent,params,nullptr);
    g_priorityReplay=previous;
}
void __fastcall ManualScriptInternalHook(void* self,void* frame,void* result) {
    // Common fast path has no lookups, allocations, locks or logging.
    void* node{};
    // The original BBFC0 unconditionally dereferences this live FFrame. Read
    // its proven packed Node field without VirtualQuery on every script call.
    if(g_manualAbilityEvent)memcpy(&node,static_cast<unsigned char*>(frame)+0x14,sizeof(node));
    if(!g_manualAbilityEvent||node!=g_manualAbilityEvent
        ||g_priorityAdmission||g_priorityReplay||g_nativeAutomaticDepth
        ||self!=Field<void*>(g_base,0x253e608)) {
        g_manualScriptInternal(self,frame,result);return;
    }
    auto locals=Field<void*>(frame,0x2c);
    if(!Readable(locals,g_manualEventSize)){g_manualScriptInternal(self,frame,result);return;}
    auto incomingAbility=ManualEventValue<void*>(locals,0);
    if(g_priorityAsyncAutomatic&&g_priorityAsyncAutomatic(self,incomingAbility)){
        const bool previous=g_priorityReplay;g_priorityReplay=true;
        g_manualScriptInternal(self,frame,result);g_priorityReplay=previous;
        if(g_priorityAutomaticConsumed)g_priorityAutomaticConsumed();return;
    }
    const auto previous=g_priorityScriptArguments;
    g_priorityScriptArguments={true,ManualEventValue<int>(locals,5),
        (ManualEventValue<unsigned>(locals,6)&g_manualEventProperties[6].mask)!=0};
    const bool handled=HandlePriorityManual(self,ManualEventValue<void*>(locals,0),ManualEventValue<void*>(locals,1),
        ManualEventValue<AutoPriorityVector>(locals,2),
        (ManualEventValue<unsigned>(locals,3)&g_manualEventProperties[3].mask)!=0,ManualEventValue<int>(locals,4));
    g_priorityScriptArguments=previous;
    if(!handled)g_manualScriptInternal(self,frame,result);
}
bool PrepareManualSkillEventPatch() {
    const unsigned char signature[]={0x40,0x53,0x55,0x56,0x57,0x48,0x81,0xec,0x88,0,0,0};
    if(!SignatureAt(0xbbfc0,signature,sizeof(signature)))return false;
    g_manualScriptInternal=reinterpret_cast<ManualScriptInternalFn>(g_base+0xbbfc0);return true;
}
LONG AttachManualSkillEventPatch() {
    return DetourAttach(reinterpret_cast<PVOID*>(&g_manualScriptInternal),reinterpret_cast<PVOID>(ManualScriptInternalHook));
}

#pragma once
// Bounded, read-only evidence for held Shift attacks on the pinned client.
bool g_warriorTraceEnabled=true;
LONG g_warriorTraceBudget=12000;
bool WarriorTraceOwner(){auto owner=NormalSpellOwner(g_base+0x308c950);return owner&&NormalSpellClass(owner)==0;}
void WarriorTraceState(const char* stage,void* self,void* ability,void* target){
    if(!g_warriorTraceEnabled)return;
    __try{
        if(!WarriorTraceOwner()||InterlockedDecrement(&g_warriorTraceBudget)<0)return;
        auto controller=Field<void*>(g_base,0x253e608);if(self&&self!=controller)return;
        auto guard=ReadAutoSkillGuard();char line[640]{};
        sprintf_s(line,"warrior-chain t=%llu %s ability=%d target=%u actions=%d critical=%d commands=%d timers=%d/%.3f/%.3f/%.3f/%.3f abilityCD=%.3f desire=%d retained=%u automatic=%u",
            GetTickCount64(),stage,ability?PriorityAbilityID(ability):0,target?Field<unsigned>(target,0xa80):0,
            guard.queuedActions,guard.cannotInterrupt,PriorityTotalCommands(controller),Field<int>(controller,0x970),
            Field<float>(controller,0x974),Field<float>(controller,0x978),Field<float>(controller,0x97c),Field<float>(controller,0x980),
            ability?Field<float>(ability,0x3d4):0.f,PriorityAbilityID(Field<void*>(g_base,0x253e790)),g_pendingManualCount,g_nativeAutomaticDepth);
        Log(line);
    }__except(EXCEPTION_EXECUTE_HANDLER){Log("warrior-chain guarded read unavailable");}
}
void WarriorTraceSelection(void* ability){
    static int previous=-1;static ULONGLONG at{};if(!g_warriorTraceEnabled)return;
    const int id=ability?PriorityAbilityID(ability):0;const auto now=GetTickCount64();
    if(id==previous&&now-at<500)return;previous=id;at=now;
    WarriorTraceState("selected",nullptr,ability,nullptr);
}
void WarriorTraceFrame(){
    static ULONGLONG at{};const auto now=GetTickCount64();if(!g_warriorTraceEnabled||now-at<750)return;at=now;
    WarriorTraceState("frame",nullptr,nullptr,nullptr);
}
void WarriorTracePacket(const char* stage,const void* packet,unsigned size){
    if(!g_warriorTraceEnabled||size<2||strcmp(stage,"receive-before")==0)return;
    const auto id=Field<unsigned short>(packet,0);
    if(id!=94&&id!=95&&id!=96&&id!=97&&id!=98&&id!=99&&id!=108)return;
    __try{
        if(!WarriorTraceOwner()||!Readable(packet,size)||InterlockedDecrement(&g_warriorTraceBudget)<0)return;
        char line[220]{},hex[65]{};const unsigned count=size<32?size:32;
        for(unsigned i=0;i<count;++i)sprintf_s(hex+2*i,sizeof(hex)-2*i,"%02X",Field<unsigned char>(packet,i));
        sprintf_s(line,"warrior-chain t=%llu %s packet=%u size=%u hex=%s",GetTickCount64(),stage,unsigned(id),size,hex);Log(line);
        WarriorTraceState(stage,nullptr,nullptr,nullptr);
    }__except(EXCEPTION_EXECUTE_HANDLER){Log("warrior-chain packet guarded read unavailable");}
}

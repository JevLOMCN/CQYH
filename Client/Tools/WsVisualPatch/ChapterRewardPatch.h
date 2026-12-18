// Include after safe-read/class helpers. Narrow to the pinned three Journey
// consumers; unrelated facade users always retain the actual native pointer.
#include "ChapterRewardContract.h"
using ChapterReputationFn=void*(__fastcall*)(void*,int);
ChapterReputationFn g_chapterReputation{};
void* __fastcall ChapterReputationHook(void* self,int force){
    const auto caller=reinterpret_cast<std::uintptr_t>(_ReturnAddress())-reinterpret_cast<std::uintptr_t>(g_base);
    auto original=g_chapterReputation(self,force);
    if(!ws::chapter::IsConsumer(caller)||!Readable(original,ws::chapter::NativeSize))return original;
    using ActorFn=void*(__fastcall*)(void*);
    auto actor=reinterpret_cast<ActorFn>(g_base+0x10f8cf0)(self);
    if(!actor||NormalSpellClass(actor)!=6||force<0||force>=64)return original;
    // Per-force storage avoids changing an earlier view if a nested Journey
    // lookup requests another chapter. No UObject ownership/string mutation.
    thread_local std::array<unsigned char,ws::chapter::ShadowSize> views[64]{};
    if(!ws::chapter::Shadow(original,ws::chapter::NativeSize,6,caller,force,views[force]))return original;
    static LONG budget=16;if(InterlockedDecrement(&budget)>=0){char message[120]{};
        sprintf_s(message,"chapter reward: class6 force=%d consumer=%llX authored8slot view",force,static_cast<unsigned long long>(caller));Log(message);}
    return views[force].data();
}
bool ChapterRewardSignatures(){
    const unsigned char prefix[]={0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10};
    const unsigned char loop[]={0x83,0xf9,0x06,0x7c,0xf5};
    if(!SignatureAt(0x10f8a70,prefix,sizeof(prefix)))return false;
    for(auto at:ws::chapter::Bounds)if(!SignatureAt(at,loop,sizeof(loop)))return false;
    return true;
}
bool InstallChapterRewardBounds(){
    const unsigned char old[]={0x83,0xf9,0x06,0x7c,0xf5},next[]={0x83,0xf9,0x07,0x7c,0xf5};
    std::size_t count=0;
    for(auto at:ws::chapter::Bounds){
        if(!WritePinned(at,old,next,sizeof(old))){
            while(count)WritePinned(ws::chapter::Bounds[--count],next,old,sizeof(old));
            Log("chapter reward rejected: bounds rolled back");return false;
        }++count;
    }
    Log("chapter reward installed: seven professions; class6-only authored reward views; original six pointers preserved");return true;
}

// Included inside the existing sidecar's anonymous namespace after its safe-read helpers.
ws::attribute_panel::GetValueFn g_attributeValue{};
ws::hit_diag::HandlerFn g_hit97{};
ws::hit_diag::LookupFn g_hitLookup{};
ws::hit_diag::PushFn g_hitPush{};
using HitTemplateFn=void*(__fastcall*)(void*,unsigned char,unsigned char,unsigned char,unsigned char);
HitTemplateFn g_hitTemplate{};
thread_local ws::hit_diag::EffectNode* g_feedbackNode{};
thread_local void* g_feedbackAbility{};

void* __fastcall HitTemplateHook(void* self,unsigned char result,unsigned char hit,unsigned char direction,unsigned char element){
    const auto caller=reinterpret_cast<std::uintptr_t>(_ReturnAddress())-reinterpret_cast<std::uintptr_t>(g_base);
    unsigned char repaired=hit,repairedDirection=direction;
    __try{if(g_feedbackNode&&g_feedbackAbility&&Readable(g_feedbackNode,sizeof(*g_feedbackNode))&&
        ws::sorcerer_hit::BodyLookup(g_feedbackNode->skill,g_feedbackNode->delta,hit,element,result,caller)){
        auto manager=reinterpret_cast<ws::hit_diag::GetterFn>(g_base+ws::hit_diag::FacadeGetterRva)();
        auto lookup=reinterpret_cast<ws::hit_diag::ActorLookupFn>(g_base+ws::hit_diag::ActorLookupRva);
        auto actor=manager?lookup(manager,g_feedbackNode->caster):nullptr;
        auto target=manager?lookup(manager,g_feedbackNode->target):nullptr;
        auto tv=target?Field<void*>(static_cast<unsigned char*>(target)+0x578,0):nullptr;
        auto tf=InImage(tv)?Field<void*>(tv,0x10):nullptr;
        int type=InImage(tf)?reinterpret_cast<ws::hit_diag::ActorTypeFn>(tf)(static_cast<unsigned char*>(target)+0x578):-1;
        auto cv=actor?Field<void*>(static_cast<unsigned char*>(actor)+0x578,0):nullptr;
        auto cf=InImage(cv)?Field<void*>(cv,0x10):nullptr;
        int casterType=InImage(cf)?reinterpret_cast<ws::hit_diag::ActorTypeFn>(cf)(static_cast<unsigned char*>(actor)+0x578):-1;
        auto av=Field<void*>(actor,0);auto wf=InImage(av)?Field<void*>(av,0xc78):nullptr;
        using WeaponFn=unsigned char(__fastcall*)(void*);
        int weapon=(casterType==2||casterType==5||casterType==6)&&InImage(wf)?reinterpret_cast<WeaponFn>(wf)(actor):-1;
        static LONG lookupBudget=16;if(InterlockedDecrement(&lookupBudget)>=0){char text[180]{};sprintf_s(text,"sorcerer body lookup skill=%u weapon=%d nativeHit=%u result=%u targetType=%d",g_feedbackNode->skill,weapon,unsigned(hit),unsigned(result),type);Log(text);}
        if(ws::sorcerer_hit::Eligible(g_feedbackNode->skill,g_feedbackNode->delta,type,weapon,hit,element,result,caller)){
            auto groups=Field<ws::sorcerer_hit::Group*>(g_feedbackAbility,0x3c0);
            int count=Field<int>(g_feedbackAbility,0x3c8),capacity=Field<int>(g_feedbackAbility,0x3cc);
            if(count>0&&count<=64&&capacity>=count&&capacity<=128&&Readable(groups,count*sizeof(*groups))){
                auto fallback=ws::sorcerer_hit::Resolve(groups,count,weapon,hit);
                if(fallback.hit){repaired=fallback.hit;repairedDirection=result==7?0:fallback.direction;
                    static LONG budget=32;if(InterlockedDecrement(&budget)>=0){char text[180]{};sprintf_s(text,"sorcerer body hit mapping skill=%u weapon=%d authoredFallback=%u direction=%u",g_feedbackNode->skill,weapon,unsigned(repaired),unsigned(repairedDirection));Log(text);}}
            }
        }
    }}__except(EXCEPTION_EXECUTE_HANDLER){repaired=hit;repairedDirection=direction;}
    return g_hitTemplate(self,result,repaired,repairedDirection,element);
}
ws_handbook::EnumLookupFn g_handbookEnum{};
using HandbookUpdateFn=void(__fastcall*)(void*,std::uint32_t);
HandbookUpdateFn g_handbookUpdate{};
using HandbookSelectFn=int(__fastcall*)(void*,std::uint32_t);
using HandbookListFn=void(__fastcall*)(void*,std::uint32_t,std::uint32_t,const void*);
using HandbookInfoFn=void(__fastcall*)(void*,std::uint32_t,std::uint32_t);
HandbookUpdateFn g_handbookDispatch{};
HandbookSelectFn g_handbookSelect{};
HandbookListFn g_handbookList{};
HandbookInfoFn g_handbookInfo{};
void HandbookTrace(const char* point,void* self,std::uint32_t a,std::uint32_t b,int result){
    __try{static LONG budget=128;if(InterlockedDecrement(&budget)>=0){char line[200]{};sprintf_s(line,"handbook selection read-only point=%s category=%u a=%u b=%u originalResult=%d",point,Field<unsigned>(self,0x168),a,b,result);Log(line);}}__except(EXCEPTION_EXECUTE_HANDLER){}
}
void __fastcall HandbookDispatchHook(void* self,std::uint32_t index){HandbookTrace("dispatch",self,index,0,0);g_handbookDispatch(self,index);}
int __fastcall HandbookSelectHook(void* self,std::uint32_t index){auto result=g_handbookSelect(self,index);HandbookTrace("resolve",self,index,0,result);return result;}
void __fastcall HandbookListHook(void* self,std::uint32_t type,std::uint32_t index,const void* filter){HandbookTrace("list",self,type,index,0);g_handbookList(self,type,index,filter);}
void __fastcall HandbookInfoHook(void* self,std::uint32_t type,std::uint32_t index){HandbookTrace("info",self,type,index,0);g_handbookInfo(self,type,index);}
thread_local bool g_insideHit97{};
volatile LONG g_attributeUiThread{};
bool g_attributeRepair{};
LONG g_handbookTokens{};
bool g_handbookRevealed{};

bool SignatureAt(std::uintptr_t rva,const unsigned char* bytes,std::size_t n){return Readable(g_base+rva,n)&&memcmp(g_base+rva,bytes,n)==0;}
bool Writable(const void* ptr,std::size_t n){
    MEMORY_BASIC_INFORMATION m{};if(!Readable(ptr,n)||!VirtualQuery(ptr,&m,sizeof(m)))return false;
    auto p=m.Protect&0xff;return (p==PAGE_READWRITE||p==PAGE_WRITECOPY||p==PAGE_EXECUTE_READWRITE||p==PAGE_EXECUTE_WRITECOPY)
        &&reinterpret_cast<std::uintptr_t>(ptr)+n<=reinterpret_cast<std::uintptr_t>(m.BaseAddress)+m.RegionSize;
}
bool WritePinned(std::uintptr_t rva,const unsigned char* expected,const unsigned char* replacement,std::size_t n){
    if(!SignatureAt(rva,expected,n))return false;DWORD old{};if(!VirtualProtect(g_base+rva,n,PAGE_EXECUTE_READWRITE,&old))return false;
    memcpy(g_base+rva,replacement,n);FlushInstructionCache(GetCurrentProcess(),g_base+rva,n);DWORD ignored{};VirtualProtect(g_base+rva,n,old,&ignored);return true;
}
unsigned char* AttributeRow(void* self,int group,int index){
    using namespace ws::attribute_panel;
    const auto count=Field<int>(self,GroupsCount);if(group<0||group>=count||count>64)return nullptr;
    auto groups=Field<unsigned char*>(self,GroupsData);if(!Readable(groups,std::size_t(count)*GroupStride))return nullptr;
    auto g=groups+group*GroupStride;const auto items=Field<int>(g,ItemsCount);
    if(index<0||index>=items||items>4096)return nullptr;auto data=Field<unsigned char*>(g,ItemsData);
    auto row=data?data+std::size_t(index)*ItemStride:nullptr;return Readable(row,ItemStride)?row:nullptr;
}
ws::attribute_panel::FStringLayout* __fastcall AttributeValueHook(void* self,ws::attribute_panel::FStringLayout* out,int group,int index){
    int cls=-1,low=0,high=0,actualLow=0,actualHigh=0,repair=-1,schema0=0,schema1=0,before6=0;
    __try{
        using namespace ws::attribute_panel;auto row=AttributeRow(self,group,index);auto listener=Field<void*>(self,Listener);auto vt=Field<void*>(listener,0);
        auto classFn=InImage(vt)?Field<void*>(vt,ListenerClassVslot):nullptr;auto attrFn=InImage(vt)?Field<void*>(vt,ListenerAttributeVslot):nullptr;
        if(InImage(classFn))cls=reinterpret_cast<ListenerClassFn>(classFn)(listener);
        // Execute the narrow numeric schema policy on the original UI calling
        // thread only. It validates all six old columns before writing six ints.
        if(row){schema0=Field<int>(row,ValueIds);schema1=Field<int>(row,ValueIds+4);before6=Field<int>(row,ValueIds+24);}
        if(g_attributeRepair&&cls==6&&row&&Writable(row,ItemStride)){
            const auto tid=static_cast<LONG>(GetCurrentThreadId());InterlockedCompareExchange(&g_attributeUiThread,tid,0);
            if(g_attributeUiThread==tid)repair=static_cast<int>(FillMissingClass6Range({row,ItemStride},group,index,cls));
        }
        if(row&&cls>=0&&cls<8){low=Field<int>(row,ValueIds+cls*4);high=Field<int>(row,ValueIdsB+cls*4);
            if(InImage(attrFn)){if(low>0&&low<256)actualLow=reinterpret_cast<ListenerAttributeFn>(attrFn)(listener,low);if(high>0&&high<256)actualHigh=reinterpret_cast<ListenerAttributeFn>(attrFn)(listener,high);}}
    }__except(EXCEPTION_EXECUTE_HANDLER){repair=-2;}
    auto result=g_attributeValue(self,out,group,index);
    __try{static LONG budget=28;if(cls==6&&InterlockedDecrement(&budget)>=0){
        char formatted[180]{};if(result&&result->count>0&&result->count<1024&&Readable(result->data,std::size_t(result->count)*sizeof(wchar_t)))
            WideCharToMultiByte(CP_UTF8,0,result->data,(result->count-1<55?result->count-1:55),formatted,sizeof(formatted)-1,nullptr,nullptr);
        char line[420]{};sprintf_s(line,"attribute read-only group=%d row=%d class=%d beforeSchema0/1/6=%d/%d/%d schema=%d/%d actual=%d/%d repair=%d original=%s",group,index,cls,schema0,schema1,before6,low,high,actualLow,actualHigh,repair,formatted);Log(line);
    }}__except(EXCEPTION_EXECUTE_HANDLER){Log("attribute diagnostic unavailable during transition");}
    return result;
}
std::uintptr_t __fastcall Hit97Hook(void* self,const void* packet,std::uintptr_t opaque){
    const bool old=g_insideHit97;g_insideHit97=true;
    __try{static LONG budget=12;if(Readable(packet,28)&&InterlockedDecrement(&budget)>=0){
        char line[320]{};sprintf_s(line,"hit97 read-only caster=%u target=%u skill=%u level=%u rune=%u serial=%u cast=%u trap=%u delta=%d parry=%u flags=%u extra=%u",
            Field<unsigned>(packet,2),Field<unsigned>(packet,13),unsigned(Field<unsigned short>(packet,6)),unsigned(Field<unsigned char>(packet,8)),unsigned(Field<unsigned char>(packet,9)),
            unsigned(Field<unsigned char>(packet,10)),unsigned(Field<unsigned char>(packet,11)),unsigned(Field<unsigned char>(packet,12)),Field<int>(packet,17),unsigned(Field<unsigned short>(packet,21)),unsigned(Field<unsigned short>(packet,25)),unsigned(Field<unsigned char>(packet,27)));Log(line);
    }}__except(EXCEPTION_EXECUTE_HANDLER){Log("hit97 diagnostic unavailable");}
    std::uintptr_t result{};__try{result=g_hit97(self,packet,opaque);}__finally{g_insideHit97=old;}return result;
}
void* __fastcall HitLookupHook(void* self,std::uint32_t key){
    auto result=g_hitLookup(self,key);
    if(g_feedbackNode&&key==ws::hit_diag::CompoundKey(g_feedbackNode->skill,g_feedbackNode->level,g_feedbackNode->rune))g_feedbackAbility=result;
    if(g_insideHit97){static LONG budget=24;if(InterlockedDecrement(&budget)>=0){char line[180]{};sprintf_s(line,"hit97 lookup key=%08X base=%08X result=%d",key,ws::hit_diag::BaseKey(key),result?1:0);Log(line);}}
    return result;
}
void __fastcall HitPushHook(void* self,ws::hit_diag::EffectNode* node){
    __try{static LONG budget=12;if(Readable(node,sizeof(*node))&&InterlockedDecrement(&budget)>=0){
        auto manager=reinterpret_cast<ws::hit_diag::GetterFn>(g_base+ws::hit_diag::FacadeGetterRva)();
        auto actor=manager?reinterpret_cast<ws::hit_diag::ActorLookupFn>(g_base+ws::hit_diag::ActorLookupRva)(manager,node->target):nullptr;
        int type=-1;auto iface=actor?static_cast<unsigned char*>(actor)+ws::hit_diag::ActorTypeInterface:nullptr;auto vt=Field<void*>(iface,0);
        auto fn=InImage(vt)?Field<void*>(vt,ws::hit_diag::ActorTypeVslot):nullptr;if(InImage(fn))type=reinterpret_cast<ws::hit_diag::ActorTypeFn>(fn)(iface);
        char line[300]{};sprintf_s(line,"hit effect read-only caster=%u target=%u skill=%u level=%u rune=%u serial=%u cast=%d index=%d flags=%08X delta=%d parry=%d actor=%d type=%d",node->caster,node->target,node->skill,node->level,node->rune,node->serial,node->castId,node->index,node->flags,node->delta,node->parry,actor?1:0,type);Log(line);
    }}__except(EXCEPTION_EXECUTE_HANDLER){Log("hit effect diagnostic unavailable during transition");}
    auto oldNode=g_feedbackNode;auto oldAbility=g_feedbackAbility;
    g_feedbackNode=g_hitTemplate?node:nullptr;g_feedbackAbility=nullptr;
    __try{g_hitPush(self,node);}__finally{g_feedbackNode=oldNode;g_feedbackAbility=oldAbility;}
}
int __fastcall HandbookEnumHook(void* self,const ws_handbook::FStringView* token,const wchar_t* enumName,int fallback){
    __try{if(token&&Readable(token,sizeof(*token))&&Readable(enumName,30)&&token->length>0&&token->length<=128&&Readable(token->data,std::size_t(token->length)*2)){
        auto value=ws_handbook::BoundedToken(*token);std::size_t len=0;while(len<32&&Readable(enumName+len,2)&&enumName[len])++len;
        if(value&&len<32){auto resolved=ws_handbook::ResolveSorcererRune({enumName,len},*value);if(resolved){InterlockedIncrement(&g_handbookTokens);return *resolved;}}
    }}__except(EXCEPTION_EXECUTE_HANDLER){}
    return g_handbookEnum(self,token,enumName,fallback);
}
void __fastcall HandbookUpdateHook(void* self,std::uint32_t category){
    __try{if(category==6&&!g_handbookRevealed){
        auto data=Field<unsigned char*>(g_base+0x3056fd0,0x694);const auto count=Field<int>(g_base+0x3056fd0,0x69c);
        const auto capacity=Field<int>(g_base+0x3056fd0,0x6a0);
        bool schema=count==7&&Readable(data,28)&&ws_handbook::ValidRuneTypes(reinterpret_cast<const int*>(data),count,capacity);
        int actualCount=-1;
        if(schema&&(Field<unsigned>(g_base,0x308eaa8)&1)){
            using CountFn=int(__fastcall*)(void*,std::uint32_t,std::uint32_t);
            actualCount=reinterpret_cast<CountFn>(g_base+0xc9d800)(g_base+0x308e410,1024,0);
        }
        static LONG budget=6;if(InterlockedDecrement(&budget)>=0){char line[180]{};sprintf_s(line,"handbook local1024 gate arrayCount=%d exactOldSixAndSeventh=%d actualRows=%d parsedTokens=%ld",count,schema?1:0,actualCount,g_handbookTokens);Log(line);}
        if(schema&&ws_handbook::ReadyToReveal(reinterpret_cast<const int*>(data),count,capacity,actualCount)){
            const unsigned char oldBranch[]={0x0f,0x84,0x3e,0x01,0,0},nops[]={0x90,0x90,0x90,0x90,0x90,0x90};
            const unsigned char bound[]={0x83,0xfe,0x06,0x7c,0xb1},oldSix[]={0x06},seven[]={0x07};
            const unsigned char reverse[]={0x3b,0xcf,0x74,0x09,0xff,0xc6,0x83,0xfe,0x06,0x7c,0xb1,0xeb,0x08,0x8b,0xc6,0xeb,0x06};
            if(SignatureAt(0xf02d14,oldBranch,6)&&SignatureAt(0xf0c11a,bound,5)&&SignatureAt(0xf02324,reverse,sizeof(reverse))&&WritePinned(0xf02d14,oldBranch,nops,6)){
                if(WritePinned(0xf0c11c,oldSix,seven,1)){
                    if(WritePinned(0xf0232c,oldSix,seven,1)){g_handbookRevealed=true;Log("handbook class6 revealed: actual localtype1024 has48 rows; original six and Air types preserved; reverse dropdown bound7");}
                    else{WritePinned(0xf0c11c,seven,oldSix,1);WritePinned(0xf02d14,nops,oldBranch,6);Log("handbook reveal rejected: reverse bound changed; both prior patches rolled back");}
                }else{WritePinned(0xf02d14,nops,oldBranch,6);Log("handbook reveal rejected: detail bound changed; display branch rolled back");}
            }
        }
    }}__except(EXCEPTION_EXECUTE_HANDLER){Log("handbook verification unavailable; seventh category remains hidden");}
    g_handbookUpdate(self,category);
}

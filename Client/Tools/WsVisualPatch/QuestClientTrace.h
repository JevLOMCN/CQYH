// Read-only Shipping quest-event diagnostics; no completion bits or data are changed.
using QuestClientEventFn=void(__fastcall*)(void*,unsigned short,int,int);
using QuestClientSetFn=void(__fastcall*)(void*,unsigned short,unsigned);
using QuestClientUploadFn=void(__fastcall*)(void*,int,int);
QuestClientEventFn g_questClientEvent{};
QuestClientSetFn g_questClientSet{};
QuestClientUploadFn g_questClientUpload{};
volatile LONG g_questTracePending{},g_questTraceQueued{};
void* QuestTraceFind(void* head,int key,std::size_t keyOffset,std::size_t nilOffset){
    if(!Readable(head,nilOffset+1))return nullptr;
    auto node=Field<void*>(head,8);
    for(int i=0;i<128&&node&&node!=head;++i){
        if(!Readable(node,nilOffset+1)||Field<unsigned char>(node,nilOffset))return nullptr;
        int current=Field<int>(node,keyOffset);
        if(current==key)return node;
        node=Field<void*>(node,key<current?0:16);
    }
    return nullptr;
}
void QuestTraceState(void* self,const char* point,unsigned short index,int value,int item){
    __try{
        auto accepted=QuestTraceFind(Field<void*>(self,0x33c),1443,0x1c,0x1259);
        auto entry=QuestTraceFind(Field<void*>(self,0x10),1443,0x18,0x29);
        auto quest=entry?Field<void*>(entry,0x20):nullptr;
        using ActorFn=void*(__fastcall*)(void*);using ClassFn=int(__fastcall*)(void*);
        auto actor=reinterpret_cast<ActorFn>(g_base+0x10f8cf0)(g_base+0x3056fd0);
        auto vt=actor?Field<void*>(actor,0):nullptr;auto fn=InImage(vt)?Field<void*>(vt,0xad8):nullptr;
        int job=InImage(fn)?reinterpret_cast<ClassFn>(fn)(actor):-1;
        auto rows=quest?Field<unsigned char*>(quest,0x41c):nullptr;
        int count=quest?Field<int>(quest,0x424):-1;
        int expected=(job>=0&&job<count&&count<=32&&Readable(rows,count*20))?Field<int>(rows,job*20):-1;
        char text[280]{};sprintf_s(text,"quest1443 read-only %s idx=%u event=%d item=%d class=%d accepted=%d template=%d classVarNum=%d expected=%d local1=%08X",point,unsigned(index),value,item,job,accepted?1:0,quest?1:0,count,expected,accepted?Field<unsigned>(accepted,0x1048):0);Log(text);
    }__except(EXCEPTION_EXECUTE_HANDLER){Log("quest1443 read-only state unavailable during transition");}
}
void __fastcall QuestClientEventHook(void* self,unsigned short index,int value,int item){
    static LONG budget=64;bool trace=index==1&&value==22&&InterlockedDecrement(&budget)>=0;
    if(trace){InterlockedExchange(&g_questTraceQueued,0);InterlockedExchange(&g_questTracePending,1);QuestTraceState(self,"before",index,value,item);}
    g_questClientEvent(self,index,value,item);
    if(trace)QuestTraceState(self,"after",index,value,item);
}
void __fastcall QuestClientSetHook(void* self,unsigned short index,unsigned value){
    if(index==1&&InterlockedCompareExchange(&g_questTracePending,0,0)){
        InterlockedExchange(&g_questTraceQueued,1);
        char text[140]{};sprintf_s(text,"quest1443 read-only queue idx=%u value=%08X uploaderEnabled=%d",unsigned(index),value,Field<int>(self,0x5c));Log(text);
    }
    g_questClientSet(self,index,value);
}
void __fastcall QuestClientUploadHook(void* self,int begin,int end){
    g_questClientUpload(self,begin,end);
    if(begin>1||end<=1||!InterlockedCompareExchange(&g_questTraceQueued,0,0))return;
    __try{
        auto packet=g_base+0x308f9a0;
        unsigned bytes=Field<unsigned short>(packet,2);
        if(Field<unsigned short>(packet,0)!=137||bytes<4||bytes>644||(bytes-4)%5)return;
        for(unsigned off=4;off<bytes;off+=5)if(Field<unsigned char>(packet,off)==1){
            char text[160]{};sprintf_s(text,"quest1443 read-only upload137 bytes=%u idx=1 value=%08X",bytes,Field<unsigned>(packet,off+1));Log(text);InterlockedExchange(&g_questTracePending,0);InterlockedExchange(&g_questTraceQueued,0);break;
        }
    }__except(EXCEPTION_EXECUTE_HANDLER){Log("quest1443 read-only upload buffer unavailable");}
}

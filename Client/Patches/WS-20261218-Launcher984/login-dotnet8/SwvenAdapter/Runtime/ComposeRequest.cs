using System.Buffers.Binary;

// Connection-local. The game-world bag remains the only authority for material, money and free slots.
internal sealed class ComposeRequest
{
    readonly object sync = new();
    byte[]? next;
    long deadline;
    int generation,remaining;
    uint expectedItem;
    bool waiting;
    static readonly Dictionary<uint,uint> FragmentRecipes = new(){
        // RECIPES from commonconfig/setting/compose.txt
        [111001]=111008,
        [111003]=111022,
        [111008]=110011,
        [111011]=99920027,
        [111012]=99920028,
        [111013]=99920029,
        [111014]=99930033,
        [111015]=99930034,
        [111016]=99930035,
        [111017]=99940024,
        [111018]=99940025,
        [111019]=99940026,
        [111045]=111048,
        [111046]=111049,
        [111047]=111050,
        [111061]=111065,
        [111062]=111066,
        [111063]=111067,
        [111064]=111068,
        [111073]=111061,
        [111074]=111062,
        [111075]=111063,
        [111076]=111064,
        [111079]=111080,
        [111082]=99920046,
        [111083]=99940039,
        [111084]=99930050,
        [111092]=111093,
        [111102]=111101,
        [111109]=39102,
        [111115]=111114,
        [111117]=99920075,
        [111118]=99940074,
        [111119]=99930076,
        [111124]=39117,
        [111127]=39110,
        [111129]=39524,
        [111302]=111303,
        [111307]=99920085,
        [111308]=99940084,
        [111309]=99930086,
        [111402]=111403,
        [111407]=99920205,
        [111408]=99940094,
        [111409]=99930096,
        [113201]=99920053,
        [113202]=99920054,
        [113203]=99920055,
        [113204]=99920056,
        [113205]=99930053,
        [113206]=99930054,
        [113207]=99930055,
        [113208]=99930056,
        [113209]=99940042,
        [113210]=99940043,
        [113211]=99940044,
        [113212]=99940045,
        [113213]=99920080,
        [113214]=99930079,
        [113215]=99940077,
        [113216]=99920090,
        [113217]=99930089,
        [113218]=99940087,
        [113219]=99920210,
        [113220]=99930099,
        [113221]=99940097,
        [113452]=99920206,
        [113454]=99930097,
        [113456]=99940095,
        [113601]=99990512,
        [113602]=99990522,
        [113603]=99990532,
        [113604]=99990542,
        [113605]=99990552,
        [113606]=99990562,
        [113607]=99990572,
        [113608]=99990516,
        [113609]=99990526,
        [113610]=99990536,
        [113611]=99990546,
        [113612]=99990556,
        [113613]=99990566,
        [113614]=99990576,
        [113615]=99990607,
        [113616]=99990627,
        [113617]=99990637,
        [113618]=99990647,
        [113619]=99990657,
        [113620]=99990667,
        [113621]=99990677,
        [113622]=99990605,
        [113623]=99990625,
        [113624]=99990635,
        [113625]=99990645,
        [113626]=99990655,
        [113627]=99990665,
        [113628]=99990675,
    };
    internal static bool Parse(ReadOnlySpan<byte> clear,out uint formula,out uint choice,out int limit,out uint expected)
    {
        formula=choice=expected=0;limit=0;
        if(clear.Length!=10||BinaryPrimitives.ReadUInt16LittleEndian(clear)!=88)return false;
        formula=BinaryPrimitives.ReadUInt32LittleEndian(clear[2..]);
        choice=BinaryPrimitives.ReadUInt32LittleEndian(clear[6..]);
        if(formula is 0 or >int.MaxValue || choice>1000)return false;
        // Only the equipment-fragment panel uses choice 1 for "all". Other panels retain explicit counts.
        bool fragment=FragmentRecipes.TryGetValue(formula,out expected);
        limit=choice==0?1:fragment&&choice==1?int.MaxValue:(int)choice;
        return true;
    }
    internal void Reset(){lock(sync){next=null;waiting=false;remaining=0;generation++;}}
    internal bool Begin(byte[] wire,byte[] single,Action<string> log)
    {
        if(wire.Length!=10||single.Length!=6)return false;
        Span<byte> data=stackalloc byte[10];wire.CopyTo(data);
        for(int i=4;i<10;i++)data[i]^=129;
        if(!Parse(data,out var formula,out var choice,out int limit,out uint expected))return false;
        lock(sync){
            if(next!=null&&Environment.TickCount64<deadline)return false;
            generation++;next=single;remaining=limit-1;expectedItem=expected;
            waiting=true;deadline=Environment.TickCount64+4000;
        }
        log($"Compose formula={formula} clientOption={choice} mode={(limit==int.MaxValue?"all":limit.ToString())}");
        return true;
    }
    internal void Result(ReadOnlySpan<byte> frame, Func<ReadOnlyMemory<byte>,CancellationToken,ValueTask> send,CancellationToken ct,Action<string> log)
    {
        int id;
        lock(sync){
            if(next==null||!waiting)return;
            if(frame.Length!=7||BinaryPrimitives.ReadUInt16LittleEndian(frame)!=261||frame[2] is not (1 or 2)
                ||(expectedItem!=0&&BinaryPrimitives.ReadUInt32LittleEndian(frame[3..])!=expectedItem)
                ||Environment.TickCount64>=deadline||remaining<=0){Reset();return;}
            waiting=false;remaining--;id=generation;
        }
        _=SendNext(id,send,ct,log);
    }
    async Task SendNext(int id,Func<ReadOnlyMemory<byte>,CancellationToken,ValueTask> send,CancellationToken ct,Action<string> log)
    {
        try{
            await Task.Delay(60,ct);
            ValueTask write;
            lock(sync){
                if(id!=generation||next==null||ct.IsCancellationRequested||Environment.TickCount64>=deadline)return;
                waiting=true;deadline=Environment.TickCount64+4000;
                write=send(next,ct);
            }
            await write;
        }catch(Exception ex) when(ex is IOException or OperationCanceledException or ObjectDisposedException or System.Net.Sockets.SocketException){
            lock(sync){if(id==generation)Reset();}
            if(!ct.IsCancellationRequested)log("Compose continuation stopped on write failure.");
        }
    }
}

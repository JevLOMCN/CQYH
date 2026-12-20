// WatchV12
using System.Diagnostics;
using System.Text.Json;

// Per-adapter, local only. Never keep packets, account information or window titles.
static partial class GuiTransitionMonitor
{
    static readonly object Sync = new();
    readonly record struct Event(long tick,string kind,int bytes,int source=-1,int slot=-1,int target=-1,int destSlot=-1);
    static readonly Queue<Event> events = new(512);
    static long lastIn,lastOut,inCount,outCount;
    static long rankPauseUntil;
    internal static bool RankPaused => Environment.TickCount64<Interlocked.Read(ref rankPauseUntil);
    internal static void RankEvent(string kind)=>Note(new(Environment.TickCount64,kind,0));
    static void Note(Event e)
    {
        lock(Sync) {
            if(events.Count>=512) events.Dequeue();
            events.Enqueue(e);
        }
    }
    internal static void FromServer(int id,int length)
    {
        long tick=Environment.TickCount64;
        Interlocked.Exchange(ref lastIn,tick); Interlocked.Increment(ref inCount);
        var name=id switch {17=>"bag.snapshot",128=>"item.change",129=>"item.swap",130=>"item.delete",
            116=>"aura.add",117=>"aura.remove",118=>"aura.update",39=>"scene",97=>"damage",
            662=>"rank.in",905=>"rank.identity",583=>"guild.identity",663=>"sabac.owner",_=>null};
        if(name!=null) Note(new(tick,name,length));
    }
    internal static void RankReady(int type,int rows,int count)
        => Note(new(Environment.TickCount64,"rank.validated",191,type,rows,count));
    internal static void FromClient(int id,ReadOnlySpan<byte> frame)
    {
        long tick=Environment.TickCount64;
        Interlocked.Exchange(ref lastOut,tick); Interlocked.Increment(ref outCount);
        switch(id) {
            case 605 when frame.Length==10:
                Note(new(tick,"rank.request",10,BitConverter.ToInt32(frame[2..]),BitConverter.ToInt32(frame[6..])));break;
            case 552 when frame.Length==10: Note(new(tick,"guild.query",10));break;
            case 34 when frame.Length==20:
                Note(new(tick,"spell.request",20,BitConverter.ToUInt16(frame[2..]),frame[4],BitConverter.ToUInt32(frame[6..])==0?0:1));break;
            case 44 when frame.Length==6: Note(new(tick,"move",6,frame[2],frame[3],frame[4],frame[5]));break;
            case 45 when frame.Length==4: Note(new(tick,"use",4,frame[2],frame[3]));break;
            case 58 when frame.Length==3: Note(new(tick,"sort",3,frame[2]));break;
            case 267 when frame.Length==26: Note(new(tick,(frame[2]&1)!=0?"auto.on":"auto.off",26));break;
            case 271: Note(new(tick,"auto.toggle",frame.Length));break;
        }
    }
    
    // Separate bounded history: combat traffic must not evict inventory evidence.
    static int mainOpen=-1, bankOpen=-1, resourceOpen=-1, capacityVersion;
    static object DescribeSlots(int id,int count,int width,int pages) {
        int total=width*pages;
        bool valid=count>=0 && count<=total;
        return new {id,total,reported=count,valid,open=valid?count:(int?)null,
            locked=valid?total-count:(int?)null,
            pages=Enumerable.Range(0,pages).Select(i=>{
                int n=Math.Clamp(count-i*width,0,width);
                return new {page=i+1,open=valid?n:(int?)null,locked=valid?width-n:(int?)null};
            }).ToArray()};
    }
    internal static object SlotStatus(int pid) {
        lock(Sync) return new {pid,utc=DateTime.UtcNow,source="serverCapacity",clientArrayLength=(int?)null,
            bag=DescribeSlots(1,mainOpen,64,1),warehouse=DescribeSlots(2,bankOpen,72,3),
            resource=DescribeSlots(7,resourceOpen,72,3)};
    }
    static readonly Queue<Event> items = new(256);
    static Event[] Inventory(long now) {
        lock(Sync) return items.Where(x=>now-x.tick<=180000).ToArray();
    }
    internal static void InventoryFrame(int op, ReadOnlySpan<byte> mapped, int main=-1,int resource=-1) {
        long tick=Environment.TickCount64;
        Event e;
        switch(op) {
            case 15 when mapped.Length==11: e=new(tick,"capacity",11,1,mapped[3],7,mapped[9]);break;
            case 17: e=new(tick,"highestSlot",mapped.Length,1,main,7,resource);break;
            case 128 when mapped.Length>=19: e=new(tick,"change",mapped.Length,mapped[17],mapped[18]);break;
            case 129 when mapped.Length==6: e=new(tick,"swap",6,mapped[2],mapped[3],mapped[4],mapped[5]);break;
            case 137 when mapped.Length==4 && mapped[2] is 1 or 2 or 7: e=new(tick,"capacityChange",4,mapped[2],mapped[3]);break;
            case 130 when mapped.Length==4: e=new(tick,"delete",4,mapped[2],mapped[3]);break;
            default:return;
        }
        lock(Sync) {
            if(op==15){
                items.Clear();mainOpen=mapped[3];bankOpen=mapped[4];resourceOpen=mapped[9];
                Interlocked.Increment(ref capacityVersion);
            }else if(op==137){
                if(mapped[2]==1)mainOpen=mapped[3];
                if(mapped[2]==2)bankOpen=mapped[3];
                if(mapped[2]==7)resourceOpen=mapped[3];
                Interlocked.Increment(ref capacityVersion);
            }
            if(items.Count>=256)items.Dequeue();
            items.Enqueue(e);
        }
    }
    static Event[] Recent(long now)
    {
        lock(Sync) return events.Where(x=>now-x.tick<=120000).ToArray();
    }
    static long Age(long now,long t)=>t==0?-1:Math.Max(0,now-t);
    static object Threads(Process p,uint ui)
    {
        var data=new List<(int id,long cpu,string state)>();
        foreach(ProcessThread thread in p.Threads) {
            try {
                var state=thread.ThreadState;
                data.Add((thread.Id,(long)thread.TotalProcessorTime.TotalMilliseconds,
                    state==System.Diagnostics.ThreadState.Wait?"Wait/"+thread.WaitReason:state.ToString()));
            } catch { }
        }
        return data.OrderByDescending(x=>x.id==ui).ThenByDescending(x=>x.cpu).Take(12)
            .Select(x=>new {x.id,x.cpu,x.state,ui=x.id==ui}).ToArray();
    }
    static void Save(string dir,string name,object report)
    {
        Directory.CreateDirectory(dir);
        var path=Path.Combine(dir,name);
        var tmp=path+".tmp";
        try {
            File.WriteAllBytes(tmp,JsonSerializer.SerializeToUtf8Bytes(report));
            File.Move(tmp,path,true);
        } finally { try {File.Delete(tmp);} catch {} }
        foreach(var f in new DirectoryInfo(dir).EnumerateFiles("hang-*.json")
                    .Where(x=>System.Text.RegularExpressions.Regex.IsMatch(x.Name,@"^hang-\d{8}-\d{6}-\d+-[a-f0-9]{8}\.json$"))
                    .OrderByDescending(x=>x.LastWriteTimeUtc).Skip(8))
            try {f.Delete();} catch {}
    }
    // This is a liveness signal. It never terminates a game or changes game traffic.
    internal static int Phase(long ms) => ms switch {
        >=60000=>5, >=20000=>4, >=10000=>3, >=2000=>2, >=500=>1,_=>0 };
    internal static async Task WatchGame(Process p,string? testDirectory=null,string? sessionName=null)
    {
        try {
            var docs=Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments);
            var dir=testDirectory??Path.Combine(docs,"My Games","GGCQYH3D","MMOGame","Logs","HangReports");
            var fallback=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"CQYHLauncher","HangReports");
            if(testDirectory==null && docs.Length==0)dir=fallback;
            var engine=new TickLog(Path.GetDirectoryName(dir)!,p.StartTime,sessionName);
            int reported=0;
            bool swapReported=false;
            var history=new Queue<object>(120);
            long since=-1,previous=-1,nextSample=0,nextPoll=0;
            bool warned=false,loop=false,swap=false;
            object? onset=null;
            nint window=0;
            string? file=null;
            int stage=0;
            var policy=new HangPolicy();
            var evidence=new StallEvidence();
            DateTime began=p.StartTime;
            string? lastMode=null;
            long lastTransition=-1;
            object? initial=null;
            int storedVersion=0;
            long nextCapacityWrite=0;
            while(!p.HasExited) {
                await Task.Delay(150).ConfigureAwait(false);
                if(p.HasExited)break;
                try {
                    int revision=Volatile.Read(ref capacityVersion);
                    if(revision!=storedVersion && Environment.TickCount64>=nextCapacityWrite){
                        nextCapacityWrite=Environment.TickCount64+1000;
                        try{
                            var folder=testDirectory??Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"CQYHLauncher","SlotStatus");
                            Directory.CreateDirectory(folder);
                            string path=Path.Combine(folder,$"slots-{p.Id}.json");
                            File.WriteAllBytes(path+".tmp",JsonSerializer.SerializeToUtf8Bytes(SlotStatus(p.Id)));
                            File.Move(path+".tmp",path,true);
                            storedVersion=revision;
                        }catch(IOException){}catch(UnauthorizedAccessException){}
                    }
                    var h=FindWindow(p.Id,true,window);
                    long tick=Environment.TickCount64;
                    try {if(tick>=nextPoll){nextPoll=tick+500;engine.Poll(tick);}} catch(IOException){} catch(UnauthorizedAccessException){}
                    string mode=h==0?"unknown":IsIconic(h)?"minimized":DualProbe.Foreground(p.Id);
                    if(mode!=lastMode){Note(new(tick,"window."+mode,0));lastTransition=tick;lastMode=mode;}
                    bool changed=h!=window||tick-previous>5000;
                    previous=tick;window=h;
                    uint ui=h==0?0:GetWindowThreadProcessId(h,out _);
                    bool? ok=h==0?null:SendMessageTimeout(h,0,0,0,0x23,100,out _)!=0;
                    if(changed || ok!=false)since=-1;
                    else if(since<0)since=tick;
                    long stalled=since<0?0:Environment.TickCount64-since;
                    int phase=Phase(stalled);
                    var decision=policy.Observe(tick,changed?null:ok,stalled,engine.Active);
                    Interlocked.Exchange(ref rankPauseUntil,decision.HoldRank?Environment.TickCount64+1000:0);
                    bool newLoop=engine.Alerts>reported,newSwap=engine.SwapFault&&!swapReported;
                    bool early=phase>=1&&!warned;
                    if(!decision.HoldRank && since<0 && stage==0 && !newLoop && !newSwap){
                        if(warned)Note(new(tick,"ui.recovered",0));
                        warned=false;onset=null;
                    }
                    if(tick<nextSample && !early && !newLoop && !newSwap && !decision.Recovered && phase<=Math.Max(1,stage))continue;
                    nextSample=tick+1000;
                    p.Refresh();
                    GetProcessIoCounters(p.Handle,out var io);
                    DualProbe.Frame? dual=null;
                    try {dual=DualProbe.Read();} catch { /* keep monitoring the primary window */ }
                    var activity=evidence.Read(p,ui,tick,stalled,Interlocked.Read(ref inCount),Interlocked.Read(ref outCount),engine.Active);
                    var sample=new {activity,mode,modeMs=tick-lastTransition,health=decision.State.ToString(),dual,utc=DateTimeOffset.UtcNow,tick,ok,ui,stalled,engine=engine.Snapshot,
                        cpuMs=(long)p.TotalProcessorTime.TotalMilliseconds,ramMB=p.WorkingSet64/1048576,
                        io.ReadBytes,io.WriteBytes,received=Interlocked.Read(ref inCount),sent=Interlocked.Read(ref outCount),
                        lastReceivedMs=Age(tick,Interlocked.Read(ref lastIn)),lastSentMs=Age(tick,Interlocked.Read(ref lastOut))};
                    if(history.Count>=120)history.Dequeue();
                    history.Enqueue(sample);
                    if(early){
                        warned=true;Note(new(tick,"ui.slow",0));
                        onset=new {sample,recent=Recent(tick)};
                    }
                    bool end=stage>0 && decision.Recovered;
                    if(!end && !newLoop && !newSwap && phase<=Math.Max(1,stage))continue;
                    loop|=newLoop;swap|=newSwap;
                    file??=$"hang-{DateTime.UtcNow:yyyyMMdd-HHmmss}-{p.Id}-{Guid.NewGuid().ToString("N")[..8]}.json";
                    var snapshot=new {sample,threads=Threads(p,ui),recent=Recent(tick),inventory=Inventory(tick),slots=SlotStatus(p.Id)};
                    initial??=new {snapshot,history=history.ToArray()};
                    var firstFault=FaultSummary.Find(Path.GetDirectoryName(dir)!,p.Id,began,ui);
                    var report=new {firstFault,version="20261217.12",pid=p.Id,initial,onset,loop,swap,
                        status=end?"recovered":
                            loop?"engine-tick-loop":swap?"item-swap-exception":"unresponsive",
                        latest=stage==0?null:snapshot};
                    try {Save(dir,file,report);} catch {Save(fallback,file,report);}
                    reported=engine.Alerts;swapReported=engine.SwapFault;
                    if(end || (newSwap && stage==0 && !decision.HoldRank)){file=null;initial=null;onset=null;stage=0;warned=loop=swap=false;}
                    else stage=Math.Max(phase,Math.Max(1,stage));
                } catch { /* a transient sampling failure is not recovery */ }
            }
        } catch { /* Never interrupt a game session for diagnostics. */ }
    }
}



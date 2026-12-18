using System.Diagnostics;
using System.Text;

// UI thread and transport are sampled independently. CPU time is cumulative per TID.
internal sealed class StallEvidence {
    uint previousUi;
    long previousCpu=-1,previousTick;
    long since=-1,baseCpu,baseIn,baseOut;
    public object Read(Process p,uint ui,long tick,long stalled,long received,long sent,bool engine){
        long cpu=-1;string? state=null;
        try {
            foreach(ProcessThread t in p.Threads){
                if(t.Id!=ui)continue;
                cpu=(long)t.TotalProcessorTime.TotalMilliseconds;
                var s=t.ThreadState;
                state=s==System.Diagnostics.ThreadState.Wait?"Wait/"+t.WaitReason:s.ToString();
                break;
            }
        }catch{ /* an exited thread has no sample */ }
        bool fresh=previousUi!=ui || tick-previousTick>5000 || previousCpu<0 || cpu<previousCpu;
        long elapsed=fresh?0:tick-previousTick;
        long? delta=fresh?null:cpu-previousCpu;
        if(stalled==0 || fresh)since=-1;
        if(stalled>0 && since<0 && cpu>=0){
            since=tick;baseCpu=cpu;baseIn=received;baseOut=sent;
        }
        previousUi=ui;previousTick=tick;previousCpu=cpu;
        long duration=since<0?0:tick-since;
        double? busy=duration<500?null:Math.Round(100.0*(cpu-baseCpu)/duration,1);
        string signal=engine?"tick-loop":stalled==0?"none":busy==null?"sampling":
            busy>=60?"ui-cpu-high":busy<=5?"ui-cpu-low":"ui-cpu-mixed";
        return new{signal,state,cpuMs=cpu<0?(long?)null:cpu,deltaMs=delta,elapsed,
            duration,busyPct=busy,receivedSinceSample=since<0?0:received-baseIn,
            sentSinceSample=since<0?0:sent-baseOut};
    }
}

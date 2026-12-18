using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.Json;

// Bounded read-only observation of our own child. No hooks, thread suspension,
// UI activation, synthetic input or changes to the game's message handling.
static partial class GuiTransitionMonitor
{
    delegate bool EnumProc(nint h, nint state);
    [StructLayout(LayoutKind.Sequential)] struct Rect { public int L,T,R,B; }
    [StructLayout(LayoutKind.Sequential)] struct IoCounters { public ulong ReadOps,WriteOps,OtherOps,ReadBytes,WriteBytes,OtherBytes; }
    [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc callback, nint state);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(nint h,out uint pid);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(nint h);
    [DllImport("user32.dll")] static extern bool IsIconic(nint h);
    [DllImport("user32.dll")] static extern bool GetClientRect(nint h,out Rect r);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetClassName(nint h,StringBuilder value,int length);
    [DllImport("user32.dll",CharSet=CharSet.Unicode,SetLastError=true)] static extern nint SendMessageTimeout(nint h,uint msg,nuint w,nint l,uint flags,uint timeout,out nuint result);
    [DllImport("kernel32.dll")] static extern bool GetProcessIoCounters(nint process,out IoCounters io);
    static nint FindWindow(int pid, bool runtime=false, nint prior=0)
    {
        // Startup still requires a visible game surface. During play the
        // original HWND remains a valid message probe when minimized.
        if(runtime && prior!=0 && GetWindowThreadProcessId(prior,out var ownerPid)!=0 &&
            ownerPid==(uint)pid && IsIconic(prior))return prior;
        nint selected=0; long largest=0;
        EnumWindows((h,_)=>{
            GetWindowThreadProcessId(h,out var owner);
            if(owner!=(uint)pid||!IsWindowVisible(h)||(!runtime && IsIconic(h))||!GetClientRect(h,out var r))return true;
            var name=new StringBuilder(128);GetClassName(h,name,128);
            if(name.ToString().StartsWith("CQYH.OwnedLogo.",StringComparison.Ordinal)||name.ToString() is "ConsoleWindowClass" or "#32770")return true;
            if(runtime && IsIconic(h) && selected==0)selected=h;
            long area=(long)(r.R-r.L)*(r.B-r.T);
            if(r.R-r.L>=320&&r.B-r.T>=200&&area>largest){largest=area;selected=h;}
            return true;
        },0);
        return selected;
    }
    public static async Task RunAsync(Process process,string output)
    {
        try
        {
            using var file=new StreamWriter(new FileStream(Path.Combine(output,"startup-transition.jsonl"),FileMode.CreateNew,FileAccess.Write,FileShare.ReadWrite),new UTF8Encoding(false)){AutoFlush=true};
            var timer=Stopwatch.StartNew();bool? previous=null;long stalledSince=-1,lastRecord=-1000; nint previousWindow=0;
            while(timer.ElapsedMilliseconds<90000&&!process.HasExited)
            {
                var h=FindWindow(process.Id);var tick=Environment.TickCount64;var elapsed=timer.ElapsedMilliseconds;
                bool? responsive=h==0?null:SendMessageTimeout(h,0,0,0,0x0001|0x0002|0x0020,50,out _)!=0;
                if(responsive==false&&stalledSince<0)stalledSince=elapsed;
                long stalledMs=stalledSince<0?0:elapsed-stalledSince;
                if(elapsed-lastRecord>=1000||responsive!=previous||h!=previousWindow)
                {
                    GetProcessIoCounters(process.Handle,out var io);
                    file.WriteLine(JsonSerializer.Serialize(new {utc=DateTimeOffset.UtcNow,tick,elapsedMs=elapsed,pid=process.Id,window=h.ToInt64(),responsive,stalledMs,cpuMs=process.TotalProcessorTime.TotalMilliseconds,readBytes=io.ReadBytes,writeBytes=io.WriteBytes}));
                    lastRecord=elapsed;
                }
                if(responsive!=false)stalledSince=-1;
                previous=responsive;previousWindow=h;
                await Task.Delay(250);
            }
            bool exited=process.HasExited;
            string? code=null;
            if(exited)try{code="0x"+unchecked((uint)process.ExitCode).ToString("X8");}catch(InvalidOperationException){}
            file.WriteLine(JsonSerializer.Serialize(new {end=true,tick=Environment.TickCount64,elapsedMs=timer.ElapsedMilliseconds,pid=process.Id,reason=exited?"child exited":"90 second bound",exitCode=code}));
        }
        catch(Exception ex)
        {
            // Observation must never fail the login session.
            try { File.AppendAllText(Path.Combine(output,"startup-transition-error.log"),ex.GetType().Name+": "+ex.Message+Environment.NewLine); } catch { }
        }
    }
}

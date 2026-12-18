using System.Diagnostics;
using System.Runtime.InteropServices;

// Passive observations only. A missing metric is unknown, never zero.
static class DualProbe
{
    [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr hwnd,out uint pid);
    [DllImport("user32.dll")] static extern bool IsIconic(IntPtr hwnd);
    [DllImport("kernel32.dll")] static extern bool GlobalMemoryStatusEx(ref Memory data);
    [StructLayout(LayoutKind.Sequential)]
    struct Memory {public uint size,load; public ulong total,free,limit,available,virt,virtualFree,extended;}
    internal record Slot(int Pid,long StartedUtc,bool? Foreground,bool? Minimized,long CpuMs,long WorkingMB,long PrivateMB);
    internal record Frame(long Tick,ulong? FreeMB,ulong? CommitHeadroomMB,List<Slot> Games,int Unknown);
    internal static string Foreground(int pid){
        GetWindowThreadProcessId(GetForegroundWindow(),out var owner);
        return owner==0?"unknown":owner==(uint)pid?"foreground":"background";
    }
    internal static Frame Read()
    {
        Memory m=new(){size=(uint)Marshal.SizeOf<Memory>()};
        bool valid=GlobalMemoryStatusEx(ref m);
        GetWindowThreadProcessId(GetForegroundWindow(),out uint front);
        List<Slot> entries=[];int unknown=0;
        foreach(var name in new[]{"MMOGame-Win64-Shipping","MMOGame-Win32-Shipping","MMOGame"})
        foreach(var p in Process.GetProcessesByName(name))
        using(p){
            try{
                var h=p.MainWindowHandle;
                entries.Add(new(p.Id,p.StartTime.ToUniversalTime().Ticks,front==0?null:front==p.Id,
                    h==0?null:IsIconic(h),(long)p.TotalProcessorTime.TotalMilliseconds,
                    p.WorkingSet64/1048576,p.PrivateMemorySize64/1048576));
            }catch(Exception e) when(e is InvalidOperationException or System.ComponentModel.Win32Exception or NotSupportedException){unknown++;}
        }
        return new(Environment.TickCount64,valid?m.free/1048576:null,valid?m.available/1048576:null,entries,unknown);
    }
}

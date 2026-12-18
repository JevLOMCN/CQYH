using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Text;

// Only adjusts windows belonging to the game process started by this session.
static class GameWindowTitle
{
 delegate bool EnumProc(nint h,nint data);
 [StructLayout(LayoutKind.Sequential)] struct Rect{public int Left,Top,Right,Bottom;}
 [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc callback,nint data);
 [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(nint h,out uint pid);
 [DllImport("user32.dll")] static extern bool IsWindowVisible(nint h);
 [DllImport("user32.dll")] static extern nint GetWindow(nint h,uint command);
 [DllImport("user32.dll")] static extern bool GetClientRect(nint h,out Rect rect);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetClassName(nint h,StringBuilder text,int size);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetWindowText(nint h,StringBuilder text,int size);
 [DllImport("user32.dll",CharSet=CharSet.Unicode,SetLastError=true)] static extern nint SendMessageTimeout(nint h,uint msg,nuint w,string text,uint flags,uint timeout,out nuint result);
 public static async Task RunAsync(Process process,string caption,Action<string> log)
 {
  if(string.IsNullOrWhiteSpace(caption))return;
  try{
   const string startupCaption="元橙永恒";
   bool reported=false;
   var started=Stopwatch.StartNew();
   while(!process.HasExited){
    nint best=0;long area=0;
    var captions=new List<nint>();
    EnumWindows((h,_)=>{
     GetWindowThreadProcessId(h,out var owner);
     if(owner!=(uint)process.Id||GetWindow(h,4)!=0||!GetClientRect(h,out var rect))return true;
     var name=new StringBuilder(128);GetClassName(h,name,128);
     if(name.ToString().StartsWith("CQYH.",StringComparison.Ordinal)||name.ToString() is "#32770" or "ConsoleWindowClass")return true;
     var title=new StringBuilder(512);GetWindowText(h,title,512);
     if(title.ToString().Contains(startupCaption,StringComparison.Ordinal))captions.Add(h);
     var a=(long)(rect.Right-rect.Left)*(rect.Bottom-rect.Top);
     if(IsWindowVisible(h)&&rect.Right-rect.Left>=320&&rect.Bottom-rect.Top>=200&&a>area){best=h;area=a;}
     return true;
    },0);
    if(best!=0&&!captions.Contains(best))captions.Add(best);
    foreach(var window in captions){
     var old=new StringBuilder(512);GetWindowText(window,old,512);
     if(old.ToString()==caption)continue;
     GetWindowThreadProcessId(window,out var owner);
     if(owner==(uint)process.Id&&SendMessageTimeout(window,0x000C,0,caption,0x0001|0x0002,50,out var applied)!=0&&applied!=0&&!reported){
      log($"游戏窗口标题已使用所选list区服前两项，启动后 {started.ElapsedMilliseconds} ms。");reported=true;
     }
    }
    await Task.Delay(started.ElapsedMilliseconds<60000?60:1000);
   }
  }catch(Exception ex){log("窗口标题同步已停止："+ex.GetType().Name);}
 }
}

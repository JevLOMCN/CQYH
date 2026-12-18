using System.Diagnostics;
using System.Text.Json.Nodes;
namespace CqyhConsole.Core;

public static class EmergencyZoneStop
{
    public sealed record Result(bool Ok,int Stopped,IReadOnlyList<string> Problems);
    static readonly string[] Services={"gameserver","gateserver","loginserver","balanceserver","manageserver","dbserver","nameserver"};
    static bool Same(string a,string b)=>string.Equals(ConsoleSettings.Normalize(Native.FinalPath(a)),ConsoleSettings.Normalize(Native.FinalPath(b)),StringComparison.OrdinalIgnoreCase);
    public static bool IsServiceImage(string root,string image)
    {
        if(string.IsNullOrWhiteSpace(root)||string.IsNullOrWhiteSpace(image))return false;
        if(Same(image,Path.Combine(root,"account/WsAccountServer.exe")))return true;
        foreach(var service in Services)foreach(var suffix in new[]{"64.exe","64_d.exe"})
            if(Same(image,Path.Combine(root,"bin",service,service+suffix)))return true;
        return Same(image,Path.Combine(root,"bin/_GUARD/guardserver64.exe"))||Same(image,Path.Combine(root,"bin/_GUARD/guardserver64_d.exe"));
    }
    public static bool IsMysql(ConsoleSettings settings,string image,string commandLine)
    {
        var ini=DbConfig.LoadMysqlIni(settings);if(ini==null||ini.BaseDir.Length==0)return false;
        var expected=Path.Combine(ini.BaseDir,"bin/mysqld.exe");
        if(!Same(image,expected)||!ConsoleSettings.Normalize(expected).StartsWith(ConsoleSettings.Normalize(settings.RuntimeRoot)+"\\",StringComparison.OrdinalIgnoreCase))return false;
        var args=Native.Arguments(commandLine);string? defaults=null,datadir=null;
        for(int i=1;i<args.Length;i++){
            var a=args[i];
            if(a.StartsWith("--defaults-extra-file",StringComparison.OrdinalIgnoreCase))return false;
            foreach(var key in new[]{"--defaults-file","--datadir"}){
                string? value=a.StartsWith(key+"=",StringComparison.OrdinalIgnoreCase)?a[(key.Length+1)..]:a.Equals(key,StringComparison.OrdinalIgnoreCase)&&i+1<args.Length?args[++i]:null;
                if(value!=null){if(key=="--defaults-file")defaults=value;else datadir=value;break;}
            }
        }
        var ownData=MysqlIniFix.ExpectedDatadir(settings.RuntimeRoot);
        if(datadir!=null&&!Same(datadir,ownData))return false;
        return defaults!=null&&Same(defaults,Path.Combine(settings.RuntimeRoot,"my.ini"))&&Same(ini.DataDir,ownData);
    }
    static bool IsController(ConsoleSettings settings,ProcessIdentity identity,string commandLine)
    {
        var name=Path.GetFileName(identity.Path);
        bool interpreter=Same(identity.Path,settings.Python)||Same(identity.Path,Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.System),"WindowsPowerShell/v1.0/powershell.exe"));
        if(!interpreter)return false;
        var scripts=new[]{"ws_runtime.py","control.py","server.ps1","hide_service_windows.py"}.Select(s=>Path.Combine(settings.RuntimeRoot,s)).ToArray();
        return Native.Arguments(commandLine).Skip(1).Any(arg=>Path.IsPathFullyQualified(arg)&&scripts.Any(script=>Same(arg,script)));
    }
    static Dictionary<int,ProcessIdentity> Find(ConsoleSettings settings,List<string> problems)
    {
        var result=new Dictionary<int,ProcessIdentity>();
        foreach(var process in Process.GetProcesses())using(process){
            try{
                if(process.Id==Environment.ProcessId)continue;
                var processName=process.ProcessName.ToLowerInvariant();
                if(processName is not ("wsaccountserver" or "mysqld" or "python" or "pythonw" or "powershell")&&!Services.Any(s=>processName==s+"64"||processName==s+"64_d")&&processName is not ("guardserver64" or "guardserver64_d"))continue;
                var id=Native.Identity(process.Id);if(id is not {} identity)continue;
                if(IsServiceImage(settings.RuntimeRoot,identity.Path)){result[process.Id]=identity;continue;}
                var name=Path.GetFileName(identity.Path);
                if(name.Equals("mysqld.exe",StringComparison.OrdinalIgnoreCase)){
                    var command=Native.CommandLine(process.Id);
                    if(command!=null&&IsMysql(settings,identity.Path,command))result[process.Id]=identity;
                    else if(identity.Path.StartsWith(ConsoleSettings.Normalize(settings.RuntimeRoot)+"\\",StringComparison.OrdinalIgnoreCase))
                        problems.Add("MySQL PID "+process.Id+" 未能核实本区配置/数据目录，未结束；请以管理员运行并检查my.ini。");
                }else if(name is "python.exe" or "pythonw.exe" or "powershell.exe"){
                    var command=Native.CommandLine(process.Id);if(command!=null&&IsController(settings,identity,command))result[process.Id]=identity;
                }
            }catch(ArgumentException){}catch(InvalidOperationException){}
        }
        return result;
    }
    static bool Kill(int pid,ProcessIdentity expected,List<string> problems,Action<string> log)
    {
        try{
            using var process=Process.GetProcessById(pid);_ = process.Handle;
            if(Native.Identity(pid) is not {} actual||actual!=expected)return false;
            process.Kill(entireProcessTree:false);
            if(!process.WaitForExit(2500)){problems.Add("PID "+pid+" 尚未退出。");return false;}
            log("已强制结束 PID "+pid+"："+expected.Path);return true;
        }catch(ArgumentException){return false;}catch(InvalidOperationException){return false;}
        catch(Exception e){problems.Add("PID "+pid+"："+e.Message+"；如权限不足，请以管理员重新打开控制台。");return false;}
    }
    static int Order(ProcessIdentity id)
    {
        var file=Path.GetFileName(id.Path).ToLowerInvariant();
        if(file is "python.exe" or "pythonw.exe" or "powershell.exe" or "cmd.exe")return 0;
        if(file.StartsWith("guardserver"))return 1;
        if(file=="mysqld.exe")return 99;
        return 10;
    }
    public static Result Stop(ConsoleSettings settings,LifecycleRunner runner,Action<string> log)
    {
        var problems=new List<string>();int stopped=0;runner.BeginEmergency();
        try{
            // Snapshot owned command descendants before killing their parent. No global Python/taskkill.
            var commands=new Dictionary<int,ProcessIdentity>();
            if(runner.ActiveCommand(settings.RuntimeRoot) is {} active&&Native.Identity(active.Pid)==active.Identity){
                commands[active.Pid]=active.Identity;var parents=Native.ParentPids();
                foreach(var pid in parents.Keys){
                    var walk=pid;var seen=new HashSet<int>();
                    while(parents.TryGetValue(walk,out var parent)&&seen.Add(walk)){
                        if(parent==active.Pid){
                            if(Native.Identity(pid) is {} id&&id.Created>=active.Identity.Created&&Path.GetFileName(id.Path).ToLowerInvariant() is "python.exe" or "pythonw.exe" or "powershell.exe" or "pwsh.exe" or "cmd.exe")commands[pid]=id;
                            break;
                        }walk=parent;
                    }
                }
            }
            foreach(var (pid,id) in commands)if(Kill(pid,id,problems,log))stopped++;
            // A second discovery catches services spawned just before the launcher was stopped.
            for(int pass=0;pass<2;pass++){
                var targets=Find(settings,problems);
                foreach(var (pid,id) in targets.OrderBy(p=>Order(p.Value)))if(Kill(pid,id,problems,log))stopped++;
            }
            var remaining=Find(settings,problems);foreach(var pair in remaining)problems.Add("仍在运行 PID "+pair.Key+"："+pair.Value.Path);
            CleanRecords(settings,problems);log("共享CertServer、其他分区、系统PID4及无法确认归属的进程未操作。");
            return new Result(remaining.Count==0&&problems.Count==0,stopped,problems.Distinct().ToArray());
        }finally{runner.EndEmergency();}
    }
    static void CleanRecords(ConsoleSettings settings,List<string> problems)
    {
        foreach(var name in new[]{"processes.json","ws-account-process.json"}){
            var path=Path.Combine(settings.RuntimeRoot,name);if(!File.Exists(path))continue;
            try{
                var node=JsonNode.Parse(File.ReadAllText(path));
                if(name=="processes.json"&&node?["processes"] is JsonObject processes){
                    foreach(var key in processes.Select(p=>p.Key).ToArray())if(processes[key]?["pid"]?.GetValue<int>() is int pid&&Exited(pid))processes.Remove(key);
                    File.WriteAllText(path,node!.ToJsonString(new(){WriteIndented=true}));
                }else if(name=="ws-account-process.json"&&node?["pid"]?.GetValue<int>() is int pid&&Exited(pid))File.Delete(path);
            }catch(Exception e){problems.Add("状态文件未刷新："+name+"："+e.Message);}
        }
    }
    static bool Exited(int pid){try{using var process=Process.GetProcessById(pid);return process.HasExited;}catch(ArgumentException){return true;}catch{return false;}}
}

using System.Diagnostics;
using System.Text;
using System.Text.Json.Nodes;
namespace CqyhConsole.Core;
public static class NewZoneService
{
    public static async Task Create(ConsoleSettings settings,string target,string name,string publicIp,DateTime date,Action<string> log)
    {
        var source=ConsoleSettings.Normalize(settings.RuntimeRoot);var root=ConsoleSettings.Normalize(target);
        if(root.Equals(source,StringComparison.OrdinalIgnoreCase)||root.StartsWith(source+"\\",StringComparison.OrdinalIgnoreCase)||source.StartsWith(root+"\\",StringComparison.OrdinalIgnoreCase))throw new ArgumentException("新区目录必须与源runtime分开，不能互相包含。");
        if(Directory.Exists(root)&&Directory.EnumerateFileSystemEntries(root).Any())throw new IOException("新区目录必须为空，不会覆盖已有分区。");
        if(!Directory.Exists(Path.Combine(source,"bin")))throw new IOException("源runtime缺少bin目录。");
        if(string.IsNullOrWhiteSpace(name)||name.IndexOfAny(new[]{'\r','\n','|','\0'})>=0)throw new ArgumentException("区名无效。");
        if(!System.Net.IPAddress.TryParse(publicIp,out var ip)||ip.AddressFamily!=System.Net.Sockets.AddressFamily.InterNetwork)throw new ArgumentException("填写公网IPv4地址。");
        MysqlMaintenance.EnsureServicesStopped(settings);
        if(MysqlPortApply.IsPortListening(33360))throw new InvalidOperationException("新区初始化使用33360端口；请先正常停止当前数据库或在新机器创建。当前版本不支持同机并行多套相同端口。");
        Directory.CreateDirectory(root);var runtime=Path.Combine(root,"runtime");Directory.CreateDirectory(runtime);
        log("开始复制独立新区程序和配置；不复制旧账号角色数据库。");
        await Task.Run(()=>CopyRuntime(source,runtime));
        foreach(var d in new[]{"private","logs","reports","bin/log"})Directory.CreateDirectory(Path.Combine(runtime,d));
        Directory.CreateDirectory(Path.Combine(root,"data/mysql"));Directory.CreateDirectory(Path.Combine(root,"database"));
        var assets=Path.Combine(AppContext.BaseDirectory,"NewRealm");
        File.Copy(Path.Combine(assets,"empty-schema.sql"),Path.Combine(root,"database/empty-schema.sql"));
        File.Copy(Path.Combine(assets,"initialize_new_realm.py"),Path.Combine(root,"initialize_new_realm.py"));
        var app=JsonNode.Parse(File.ReadAllText(Path.Combine(source,"private/appsettings.json")))!;
        foreach(var server in app["Servers"]!.AsArray()){
            server!["Name"]=name;server["Endpoint"]="__PUBLIC_IP__:18701";server["BackendKey"]="__BACKEND_KEY__";server["GameAuthConfigPath"]="__AUTH_CONFIG__";
            server["ConnectionString"]="Server=127.0.0.1;Port=33360;Database=cqyh_name;User ID=cqyh_local;Password=__DB_PASSWORD__;SslMode=Preferred";
        }
        File.WriteAllText(Path.Combine(runtime,"private/appsettings.template.json"),app.ToJsonString(),new UTF8Encoding(false));
        var layout=JsonNode.Parse(File.ReadAllText(Path.Combine(source,"runtime-layout.json")))!;
        layout["account_exe"]="account/WsAccountServer.exe";layout["account_config"]="private/appsettings.json";layout["ws_endpoint"]="__PUBLIC_IP__:18701";
        File.WriteAllText(Path.Combine(runtime,"runtime-layout.json"),layout.ToJsonString());
        var common=Path.Combine(runtime,"bin/globalconfig/commonconfig.lua");
        if(File.Exists(common)){
            var text=File.ReadAllText(common);var literal="\""+name.Replace("\\","\\\\").Replace("\"","\\\"")+"\"";
            text=System.Text.RegularExpressions.Regex.Replace(text,"""(?m)^(\s*szAreaName\s*=\s*)(["\x27])(?:\\.|(?!\2)[^\r\n\\])*\2""",m=>m.Groups[1].Value+literal);
            File.WriteAllText(common,text,new UTF8Encoding(false));
        }
        HiddenLaunchPolicy.Apply(runtime);
        var info=new ProcessStartInfo(settings.Python){WorkingDirectory=root,UseShellExecute=false,CreateNoWindow=true,RedirectStandardOutput=true,RedirectStandardError=true,RedirectStandardInput=true,StandardOutputEncoding=Encoding.UTF8,StandardErrorEncoding=Encoding.UTF8,StandardInputEncoding=new UTF8Encoding(false)};
        info.Environment["PYTHONIOENCODING"]="utf-8";info.ArgumentList.Add("-u");info.ArgumentList.Add(Path.Combine(root,"initialize_new_realm.py"));
        using var p=Process.Start(info)??throw new IOException("无法启动新区初始化程序");
        var output=p.StandardOutput.ReadToEndAsync();var error=p.StandardError.ReadToEndAsync();
        await p.StandardInput.WriteAsync(publicIp+"\n"+date.ToString("yyyy-MM-dd")+"\n");p.StandardInput.Close();
        await p.WaitForExitAsync();var stdout=await output;var stderr=await error;log(stdout);
        if(p.ExitCode!=0)throw new IOException("新区初始化失败，目录已保留，不会删除："+root+"\n"+stderr+"\n"+stdout);
        File.WriteAllText(Path.Combine(root,"zone-name.txt"),name,new UTF8Encoding(false));
        log("新区已创建，数据库初始化后已停止，游戏服尚未启动："+runtime);
    }
    public static void CopyRuntime(string source,string destination)
    {
        foreach(var file in Directory.EnumerateFiles(source,"*",SearchOption.AllDirectories)){
            var rel=Path.GetRelativePath(source,file);var parts=rel.Split(Path.DirectorySeparatorChar);var name=Path.GetFileName(file);
            if(parts.Any(x=>x is "logs" or "log" or "cache" or "reports" or "backups" or "__pycache__" or "private" or "data" or "my_sql"))continue;
            if(name=="new-role-test-mode.flag"||name.Contains(".bak",StringComparison.OrdinalIgnoreCase)||name.Contains("lockedbak")||new[]{".pdb",".ilk",".lib",".obj",".lock",".pid",".pyc"}.Contains(Path.GetExtension(name)))continue;
            if(parts.Length==1&&name is "credentials.json" or "mysql-admin.cnf" or "database-imported.flag" or ".cqyh-python" or "processes.json" or "ws-account-process.json" or "my.ini" or "runtime-layout.json")continue;
            var target=Path.Combine(destination,rel);Directory.CreateDirectory(Path.GetDirectoryName(target)!);File.Copy(file,target,false);
        }
    }
}

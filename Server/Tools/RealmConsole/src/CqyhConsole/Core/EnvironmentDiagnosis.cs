using System.Text;
using System.Text.Json.Nodes;
using System.Text.RegularExpressions;
namespace CqyhConsole.Core;
public sealed record DiagnosticIssue(string Item,bool Ok,string Actual,string Expected,string File,string Help,Action? Fix=null);
public static class EnvironmentDiagnosis
{
    static string ReadIni(string path,string section,string key)
    {
        if(!File.Exists(path))return "";string current="";
        foreach(var raw in File.ReadAllLines(path)){var line=raw.Trim();if(line.StartsWith('['))current=line.Trim('[',']');else if(current.Equals(section,StringComparison.OrdinalIgnoreCase)&&line.Contains('=')){int at=line.IndexOf('=');if(line[..at].Trim().Equals(key,StringComparison.OrdinalIgnoreCase))return line[(at+1)..].Trim();}}
        return "";
    }
    public static void WriteIni(string path,string section,string key,string value)
    {
        var bytes=File.ReadAllBytes(path);var text=Encoding.UTF8.GetString(bytes).TrimStart('\ufeff');var lines=text.Replace("\r\n","\n").Split('\n').ToList();
        int start=lines.FindIndex(l=>l.Trim().Equals("["+section+"]",StringComparison.OrdinalIgnoreCase));
        if(start<0){lines.Add("["+section+"]");lines.Add(key+"="+value);}else{
            int end=lines.FindIndex(start+1,l=>l.TrimStart().StartsWith('['));if(end<0)end=lines.Count;
            int at=lines.FindIndex(start+1,end-start-1,l=>l.TrimStart().StartsWith(key+"=",StringComparison.OrdinalIgnoreCase)||Regex.IsMatch(l,@"^\s*"+Regex.Escape(key)+@"\s*="));
            if(at<0)lines.Insert(end,key+"="+value);else lines[at]=key+"="+value;
        }
        EditableTable.SaveBytes(path,Encoding.UTF8.GetBytes(string.Join("\r\n",lines)),bytes);
    }
    public static async Task<List<DiagnosticIssue>> Scan(ConsoleSettings s,string publicIp)
    {
        var result=new List<DiagnosticIssue>();
        void Add(string item,bool ok,string actual,string expected,string path,string help,Action? fix=null)=>result.Add(new(item,ok,actual,expected,path,help,fix));
        Add("Python",File.Exists(s.Python),s.Python,"已安装的Python 3.11+",Path.Combine(AppContext.BaseDirectory,"console.json"),"在目录与入口页面选择真实python.exe，不能使用WindowsApps占位程序。");
        var ep=EndpointConfig.Load(s);var layout=Path.Combine(s.RuntimeRoot,"runtime-layout.json");
        bool validPublic=System.Net.IPAddress.TryParse(publicIp,out _);
        Add("公布的WS公网地址",validPublic&&ep.PublicIp==publicIp,ep.PublicIp+":"+ep.WsPort,publicIp+":"+ep.WsPort,layout,"填写客户端能访问的公网IP；云服务器公网IP不要求存在于本机网卡。",validPublic?()=>{ep.PublicIp=publicIp;EndpointConfig.Apply(s,ep);}:null);
        string ws=Path.Combine(s.Bin,"ws-compat.ini");var listen=ReadIni(ws,"WS","ListenAddress");
        Add("Gate监听地址",listen=="0.0.0.0",listen,"0.0.0.0",ws,"云服务器应监听所有本机IPv4；不要绑定仅经NAT映射的公网地址。",File.Exists(ws)?()=>WriteIni(ws,"WS","ListenAddress","0.0.0.0"):null);
        var sync=EndpointConfig.EndpointSyncHint(s);Add("账号/WS入口一致性",sync==null,sync??"一致","账号服、Gate、layout端口一致",layout,"使用目录与入口页保存同一套公网地址与端口。",()=>EndpointConfig.Apply(s,ep));
        // All native server IP declarations are visible, with file and field names.
        if(Directory.Exists(s.GlobalConfig))foreach(var path in Directory.EnumerateFiles(s.GlobalConfig,"*.lua")){
            var text=File.ReadAllText(path);var active=Regex.Replace(text,@"--[^\r\n]*","");
            foreach(Match m in Regex.Matches(active,"(?<field>sz[A-Za-z0-9_]*(?:IP|IPAddress|Address))\\s*=\\s*\"(?<ip>[^\"]+)\"")){
                var field=m.Groups["field"].Value;var ip=m.Groups["ip"].Value;bool local=ip is "127.0.0.1" or "localhost" or "0.0.0.0";
                bool isConnect=field.Contains("DB")||field.Contains("Guard")||field.Contains("Remote")||field.Contains("Launch");if(isConnect&&ip=="0.0.0.0")local=false;
                string expected=isConnect?"127.0.0.1":"127.0.0.1 或 0.0.0.0";string captured=m.Value;var chosen=isConnect?"127.0.0.1":"0.0.0.0";
                Add(Path.GetFileName(path)+" / "+field,local,ip,expected,path,"单机部署内部服务应使用回环地址；跨机部署请保留你的实际内网地址，不使用统一修复。",local?null:()=>{
                    var bytes=File.ReadAllBytes(path);var before=Encoding.UTF8.GetString(bytes);if(!before.Contains(captured))throw new IOException("文件已变化，重新诊断");EditableTable.SaveBytes(path,Encoding.UTF8.GetBytes(before.Replace(captured,captured.Replace(ip,chosen))),bytes);
                });
            }
        }
        var dataCheck=MysqlIniFix.CheckDataDirectory(s.RuntimeRoot);
        Add("MySQL数据目录归属",dataCheck.Ok,dataCheck.Current,dataCheck.Expected,Path.Combine(s.RuntimeRoot,"my.ini"),dataCheck.Message,dataCheck.Ok?null:()=>MysqlIniFix.EnsureLocalPaths(s.RuntimeRoot));
        foreach(var issue in MysqlIniFix.DiagnosePaths(s.RuntimeRoot))Add("MySQL路径",false,issue,"与当前runtime同目录",Path.Combine(s.RuntimeRoot,"my.ini"),"移动发布目录后需要重定位basedir/datadir/log/pid。",()=>MysqlIniFix.EnsureLocalPaths(s.RuntimeRoot));
        var db=DbConfig.Effective(s);var native=DbConfig.LoadGameDb(s);
        Add("数据库连接目标",db.Host==native.Host&&db.Port==native.Port,db.Host+":"+db.Port,native.Host+":"+native.Port,Path.Combine(AppContext.BaseDirectory,"console.json"),"控制台数据库覆盖不能与游戏实际连接地址不同；在数据库页点击从区服配置重载。");
        Add("角色库名",Regex.IsMatch(db.RoleDb,@"\A[A-Za-z0-9_]+\z"),db.RoleDb,"实际角色库",native.SourceFile,"在area_config.local.lua DB配置中设置szDBName。");
        try{var rows=await MysqlMaintenance.Run(s,"SELECT COUNT(*) FROM "+MysqlMaintenance.Identifier(db.RoleDb)+".version; SELECT COUNT(*) FROM "+MysqlMaintenance.Identifier(db.RoleDb)+".role;");Add("MySQL登录及角色表",true,"已连通，版本与角色表可读取","可认证并读取本区表",native.SourceFile,"角色数据没有被修改。");}
        catch(Exception ex){Add("MySQL登录及角色表",false,ex.Message,"可认证并读取本区表",native.SourceFile,"2003/10061：数据库未启动或端口不对；1045：账号密码或授权不对；1049/1146：库或表尚未初始化。按错误原因处理，不清空已有数据库。");}
        var ns=Path.Combine(s.Bin,"nameserver/nameserver.ini");if(!File.Exists(ns))ns=Path.Combine(s.Bin,"nameserver.ini");
        if(File.Exists(ns))foreach(var (key,expected) in new[]{("ip",native.Host),("port",native.Port.ToString()),("db_name","cqyh_names"),("account",native.Account)}){
            var actual=ReadIni(ns,"db",key);var filename=ns;
            Add("NameServer数据库 / "+key,actual==expected,actual,expected,ns,"NameServer独立读取INI，修改Lua的NS块不会替代此处。",()=>WriteIni(filename,"db",key,expected));
        }
        if(File.Exists(ns)){
            var file=ns;var password=ReadIni(file,"db","password");
            Add("NameServer数据库密码",password==native.Password,password==native.Password?"与本区数据库配置一致":"与本区数据库配置不同（不显示密码）","本区有效数据库密码",file,"独立NameServer的INI密码也需要同步。",()=>WriteIni(file,"db","password",native.Password));
        }
        var accountPath=Path.Combine(s.RuntimeRoot,"private/appsettings.json");
        if(File.Exists(accountPath))try{
            var account=JsonNode.Parse(File.ReadAllText(accountPath))!;
            foreach(var (key,expected) in new[]{("Listen","0.0.0.0:"+ep.AccountPort),("BackendListen","http://127.0.0.1:"+ep.BackendPort+"/")}){
                var actual=account[key]?.GetValue<string>()??"";var field=key;var desired=expected;
                Add("账号服监听 / "+key,actual==expected,actual,expected,accountPath,"外部账号入口监听本机全部IPv4；后端票据验证仅监听回环。公布公网IP与本机监听地址分开。",()=>{
                    var bytes=File.ReadAllBytes(accountPath);var node=JsonNode.Parse(bytes)!;node[field]=desired;EditableTable.SaveBytes(accountPath,Encoding.UTF8.GetBytes(node.ToJsonString(new(){WriteIndented=true})),bytes);
                });
            }
            foreach(var server in account["Servers"]!.AsArray()){
                var expectedAuth=Path.Combine(s.Bin,"loginserver/auth-ticket.ini");var actualAuth=server!["GameAuthConfigPath"]?.GetValue<string>()??"";
                Add("账号票据配置路径",ConsoleSettings.Normalize(actualAuth)==ConsoleSettings.Normalize(expectedAuth)&&File.Exists(expectedAuth),actualAuth,expectedAuth,accountPath,"移动目录后此路径不能继续指向开发电脑或其他分区。",()=>{
                    var bytes=File.ReadAllBytes(accountPath);var node=JsonNode.Parse(bytes)!;foreach(var srv in node["Servers"]!.AsArray())srv!["GameAuthConfigPath"]=expectedAuth.Replace('\\','/');EditableTable.SaveBytes(accountPath,Encoding.UTF8.GetBytes(node.ToJsonString(new(){WriteIndented=true})),bytes);
                });
                var cs=new System.Data.Common.DbConnectionStringBuilder{ConnectionString=server!["ConnectionString"]!.GetValue<string>()};
                string S(params string[] keys){foreach(var k in keys)if(cs.TryGetValue(k,out var v))return v.ToString()??"";return "";}
                var target=S("Server","Host")+":"+S("Port")+"/"+S("Database");var expected=native.Host+":"+native.Port+"/"+native.RoleDb;
                Add("账号服数据库目标",target==expected,target,expected,accountPath,"账号服可以使用独立账号，但服务器、端口、角色库必须指向本区。一键修复仅对齐目标，保留已有账号密码。",()=>{
                    var bytes=File.ReadAllBytes(accountPath);var node=JsonNode.Parse(bytes)!;
                    foreach(var srv in node["Servers"]!.AsArray()){
                        var builder=new System.Data.Common.DbConnectionStringBuilder{ConnectionString=srv!["ConnectionString"]!.GetValue<string>()};
                        builder.Remove("Host");builder["Server"]=native.Host;builder["Port"]=native.Port;builder["Database"]=native.RoleDb;srv["ConnectionString"]=builder.ConnectionString;
                    }
                    EditableTable.SaveBytes(accountPath,Encoding.UTF8.GetBytes(node.ToJsonString(new(){WriteIndented=true})),bytes);
                });
                try{
                    var port=int.TryParse(S("Port"),out var p)?p:3306;
                    var cfg=new GameDbConfig(S("Server","Host"),port,S("User ID","UserID","Uid","User"),S("Password","Pwd"),S("Database"));
                    await MysqlMaintenance.Run(s,"SELECT COUNT(*) FROM "+MysqlMaintenance.Identifier(cfg.RoleDb)+".user;",connection:cfg);
                    Add("账号服数据库认证",true,"独立账号实际连接成功","可认证并读取本区账号表",accountPath,"连接测试只读，没有修改账号。");
                }catch(Exception ex){Add("账号服数据库认证",false,ex.Message,"可认证并读取本区账号表",accountPath,"修改此文件ConnectionString的账号密码或数据库授权；控制台能连接不等于账号服的独立账号也能连接。");}
                var backend=ReadIni(ws,"WS","BackendKey");bool keys=backend.Length>0&&server["BackendKey"]?.GetValue<string>()==backend&&ReadIni(Path.Combine(s.Bin,"loginserver/auth-ticket.ini"),"Group1","Key")==backend;
                Add("账号票据密钥一致性",keys,keys?"三处一致（不显示密钥）":"Gate/账号服/Login密钥不同","三处使用相同的本区密钥",accountPath,"密钥不一致会导致登录票据校验失败；请同步本区密钥，不复用其他区。",()=>{
                    if(backend.Length==0)throw new IOException("Gate密钥为空，需要先设置本区密钥");
                    var bytes=File.ReadAllBytes(accountPath);var node=JsonNode.Parse(bytes)!;foreach(var srv in node["Servers"]!.AsArray())srv!["BackendKey"]=backend;EditableTable.SaveBytes(accountPath,Encoding.UTF8.GetBytes(node.ToJsonString(new(){WriteIndented=true})),bytes);WriteIni(Path.Combine(s.Bin,"loginserver/auth-ticket.ini"),"Group1","Key",backend);
                });
            }
        }catch(Exception ex){Add("账号服JSON配置",false,ex.Message,"合法JSON与数据库连接字符串",accountPath,"修复JSON格式或用新区创建功能生成独立配置。");}
        var listeners=Native.TcpListeners();foreach(var port in new[]{ep.WsPort,ep.AccountPort,ep.BackendPort,db.Port}){
            if(!listeners.TryGetValue(port,out var pid))Add("端口 "+port,true,"未监听","启动前空闲；启动后属于本区",s.RuntimeRoot,"未启动时端口空闲属于正常状态。");
            else{var image=Native.Identity(pid)?.Path??"无法读取镜像";var own=image.StartsWith(ConsoleSettings.Normalize(s.RuntimeRoot)+"\\",StringComparison.OrdinalIgnoreCase);var http=pid==4&&port==ep.BackendPort;
                Add("端口 "+port,own||http,$"PID {pid} / {image}","属于当前分区",s.RuntimeRoot,http?"PID4可能是账号后端HTTP.sys监听，不能据此强杀System。":"若被其他目录程序占用，先核对进程路径，再停对应旧服或更换本区端口；不会自动杀进程。");}
        }
        if(!result.Any(x=>x.Item=="MySQL路径"))Add("MySQL目录结构",true,"路径与当前区一致","当前runtime及data/mysql",Path.Combine(s.RuntimeRoot,"my.ini"),"路径检查通过。");
        return result;
    }
}

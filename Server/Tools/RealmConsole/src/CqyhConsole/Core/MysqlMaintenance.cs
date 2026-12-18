using System.Diagnostics;
using System.Text;
using System.Text.RegularExpressions;
namespace CqyhConsole.Core;
public static class MysqlMaintenance
{
    public static string Identifier(string s)=>Regex.IsMatch(s,@"\A[A-Za-z0-9_]+\z")?"`"+s+"`":throw new ArgumentException("数据库或表名称无效："+s);
    public static void RequireGameDatabase(string s)
    {
        Identifier(s);
        if(new[]{"mysql","sys","information_schema","performance_schema"}.Contains(s,StringComparer.OrdinalIgnoreCase))throw new ArgumentException("禁止清理系统数据库："+s);
    }
    public static async Task<string> Run(ConsoleSettings s,string sql,string? tool=null,IEnumerable<string>? extra=null,GameDbConfig? connection=null,bool admin=false)
    {
        var mysql=DbConfig.FindMysqlExe(s)??throw new FileNotFoundException("没有找到mysql.exe");
        var cfg=connection??DbConfig.Effective(s);string executable=tool==null?mysql:Path.Combine(Path.GetDirectoryName(mysql)!,tool);
        var cnf=Path.Combine(Path.GetTempPath(),"cqyh-db-"+Guid.NewGuid().ToString("N")+".cnf");
        if(cfg.Password.IndexOfAny(new[]{'\r','\n','\0'})>=0)throw new ArgumentException("数据库密码配置含有无效换行");
        if(admin){
            cnf=Path.Combine(s.RuntimeRoot,"mysql-admin.cnf");
            if(!File.Exists(cnf))throw new FileNotFoundException("本区缺少 mysql-admin.cnf，请选择区服配置。");
        }else File.WriteAllText(cnf,"[client]\npassword=\""+cfg.Password.Replace("\\","\\\\").Replace("\"","\\\"")+"\"\n",new UTF8Encoding(false));
        try{
            var info=new ProcessStartInfo(executable){UseShellExecute=false,CreateNoWindow=true,RedirectStandardOutput=true,RedirectStandardError=true,RedirectStandardInput=true,StandardOutputEncoding=Encoding.UTF8,StandardErrorEncoding=Encoding.UTF8,StandardInputEncoding=new UTF8Encoding(false)};
            foreach(var a in new[]{"--defaults-file="+cnf.Replace((char)92,(char)47),"--no-login-paths","--host="+cfg.Host,"--port="+cfg.Port,"--user="+cfg.Account,"--protocol=TCP","--default-character-set=utf8mb4"})info.ArgumentList.Add(a);
            info.Environment.Remove("MYSQL_PWD");
            // mysql.exe supports this option; the shipped mysqldump.exe does not.
            if(tool==null)info.ArgumentList.Add("--connect-timeout=5");
            if(extra!=null)foreach(var a in extra)info.ArgumentList.Add(a);
            if(tool==null){info.ArgumentList.Add("--batch");info.ArgumentList.Add("--skip-column-names");}
            using var p=Process.Start(info)??throw new IOException("无法启动MySQL工具");
            var stdout=p.StandardOutput.ReadToEndAsync();var stderr=p.StandardError.ReadToEndAsync();
            await p.StandardInput.WriteAsync(sql);p.StandardInput.Close();
            // Never abandon a dump or destructive SQL mid-flight because a UI timer expired.
            await p.WaitForExitAsync();var error=await stderr;var output=await stdout;
            if(p.ExitCode!=0){
                if(Regex.IsMatch(error,@"\b1045\b"))
                    throw new IOException($"MySQL 1045，{cfg.Account} 在 {cfg.Host}:{cfg.Port} 登录被拒。请核对本区配置或切换清档页的连接来源，再执行「只备份验证」。");
                throw new IOException(error.Trim());
            }
            return output;
        }finally{if(!admin)File.Delete(cnf);}
    }
    public static void EnsureServicesStopped(ConsoleSettings s)
    {
        var snapshot=RuntimeStatus.Take(s,false);
        if(snapshot.Error!=null||snapshot.Services.Any(x=>x.Alive&&x.Def.Key is not ("mysql" or "certserver")))throw new InvalidOperationException("先正常停止本区游戏及账号服，仅MySQL可以保持运行。");
        var prefix=ConsoleSettings.Normalize(s.RuntimeRoot)+"\\";
        foreach(var pid in Native.ParentPids().Keys){
            var path=Native.Identity(pid)?.Path;
            if(path==null||!path.StartsWith(prefix,StringComparison.OrdinalIgnoreCase))continue;
            if(path.Contains("\\vendor\\",StringComparison.OrdinalIgnoreCase)||path.Contains("\\certserver\\",StringComparison.OrdinalIgnoreCase))continue;
            if(path.Contains("\\bin\\",StringComparison.OrdinalIgnoreCase)||path.EndsWith("WsAccountServer.exe",StringComparison.OrdinalIgnoreCase))throw new InvalidOperationException("本区仍有存活进程（含未记入状态文件的进程），先正常停止："+path);
        }
    }
    public static void EnsureStopped(ConsoleSettings s)
    {
        EnsureServicesStopped(s);
        var db=DbConfig.Effective(s);if(db.Host is not ("127.0.0.1" or "localhost" or "::1"))throw new InvalidOperationException("清档只支持当前本地数据库，不能清理远程或共享库。");
        var file=DbConfig.LoadGameDb(s);if(file.Host!=db.Host||file.Port!=db.Port)throw new InvalidOperationException("控制台数据库覆盖与区服配置不同；先在数据库页对齐配置。");
        RequireGameDatabase(db.RoleDb);if(db.LogDb.Length>0)RequireGameDatabase(db.LogDb);
        var dataCheck=MysqlIniFix.CheckDataDirectory(s.RuntimeRoot);
        if(!dataCheck.Ok)throw new InvalidOperationException(dataCheck.Message);
        if(!Native.TcpListeners().TryGetValue(db.Port,out var pid))throw new InvalidOperationException("本区MySQL尚未启动，请先点击只启动本区MySQL。");
        var image=Native.Identity(pid)?.Path??"";
        if(!image.StartsWith(ConsoleSettings.Normalize(s.RuntimeRoot)+"\\",StringComparison.OrdinalIgnoreCase))throw new InvalidOperationException("MySQL监听进程不属于当前runtime，禁止清理其他目录或共享数据库。");
    }
    public static GameDbConfig MaintenanceDb(ConsoleSettings s,int source) => source switch {
        0 => DbConfig.LoadGameDb(s),
        1 => DbConfig.Effective(s),
        2 => DbConfig.LoadGameDb(s) with {Account="root",Password="",SourceFile="runtime/mysql-admin.cnf"},
        _ => throw new ArgumentOutOfRangeException(nameof(source))
    };
    static ConsoleSettings Freeze(ConsoleSettings s,int source) => new(){
        RuntimeRoot=s.RuntimeRoot,ReleaseRoot=s.ReleaseRoot,Python=s.Python,
        MysqlUser=source==1?s.MysqlUser:"",MysqlPassword=source==1?s.MysqlPassword:"",
        MysqlHost=source==1?s.MysqlHost:"",MysqlPort=source==1?s.MysqlPort:0
    };
    public static async Task<string> BackupOnly(ConsoleSettings s,bool logs,int source=0)
    {
        var frozen=Freeze(s,source);
        return (await Backup(frozen,logs,source)).folder;
    }
    static async Task<(string folder,GameDbConfig db,HashSet<string> databases)> Backup(ConsoleSettings s,bool logs,int source)
    {
        EnsureStopped(s);
        var db=MaintenanceDb(s,source);
        if(string.IsNullOrWhiteSpace(db.Account))throw new InvalidDataException("未读取到数据库账号，请核对区服配置。");
        var port=await Run(s,"SELECT @@port;",connection:db,admin:source==2);
        if(port.Trim()!=db.Port.ToString())throw new InvalidDataException("MySQL 实例端口与本区不一致，已停止。");
        var names=PortConfig.ReadLuaString(Path.Combine(s.GlobalConfig,"nsconfig.lua"),"szDBName")??"";
        // This build's NameServer uses nameserver.ini before Lua.
        var ini=Path.Combine(s.Bin,"nameserver","nameserver.ini");if(!File.Exists(ini))ini=Path.Combine(s.Bin,"nameserver.ini");if(File.Exists(ini)){
            var hit=Regex.Match(File.ReadAllText(ini),@"(?m)^\s*db_name\s*=\s*([^\s;]+)");if(hit.Success)names=hit.Groups[1].Value;
        }
        var databases=new HashSet<string>(StringComparer.OrdinalIgnoreCase){db.RoleDb};
        if(names.Length>0)databases.Add(names);if(logs&&db.LogDb.Length>0)databases.Add(db.LogDb);
        var backup=Path.Combine(s.RuntimeRoot,"backups","wipe-"+DateTime.Now.ToString("yyyyMMdd-HHmmss")+"-"+Guid.NewGuid().ToString("N")[..6]);
        Directory.CreateDirectory(backup);
        foreach(var name in databases){
            RequireGameDatabase(name);
            var target=Path.Combine(backup,name+".sql");
            var partial=target+".partial";
            await Run(s,"","mysqldump.exe",new[]{"--no-tablespaces","--set-gtid-purged=OFF","--skip-lock-tables","--hex-blob","--result-file="+partial,"--databases",name},db,source==2);
            if(!File.Exists(partial)||new FileInfo(partial).Length==0||
                !File.ReadLines(partial).Any(line=>line.StartsWith("CREATE TABLE ",StringComparison.OrdinalIgnoreCase)))
                throw new InvalidDataException("备份没有有效表结构，已停止。库名 "+name);
            File.Move(partial,target);
        }
        return (backup,db,databases);
    }
    public static async Task<string> Wipe(ConsoleSettings settings,bool logs,bool accounts,int source=0)
    {
        var s=Freeze(settings,source);
        var (backup,db,databases)=await Backup(s,logs,source);
        EnsureStopped(s);
        if(MaintenanceDb(s,source)!=db)throw new IOException("区服数据库配置已改变，请重新确认。");
        var sql=new StringBuilder("SET FOREIGN_KEY_CHECKS=0;\n");
        foreach(var name in databases){
            var tables=(await Run(s,"SHOW TABLES FROM "+Identifier(name)+";",connection:db,admin:source==2)).Split('\n',StringSplitOptions.RemoveEmptyEntries|StringSplitOptions.TrimEntries);
            foreach(var table in tables){
                if(table.Equals("version",StringComparison.OrdinalIgnoreCase))continue;
                if(!accounts&&table.Equals("user",StringComparison.OrdinalIgnoreCase))continue;
                bool isLog=table.StartsWith("logdata",StringComparison.OrdinalIgnoreCase)||table.EndsWith("_log",StringComparison.OrdinalIgnoreCase);
                if(!logs&&(isLog||name.Equals(db.LogDb,StringComparison.OrdinalIgnoreCase)&&!name.Equals(db.RoleDb,StringComparison.OrdinalIgnoreCase)))continue;
                sql.Append("DELETE FROM ").Append(Identifier(name)).Append('.').Append(Identifier(table)).AppendLine(";");
            }
        }
        sql.AppendLine("SET FOREIGN_KEY_CHECKS=1;");
        File.WriteAllText(Path.Combine(backup,"executed.sql"),sql.ToString(),new UTF8Encoding(false));
        EnsureStopped(s);await Run(s,sql.ToString(),connection:db,admin:source==2);return backup;
    }
}

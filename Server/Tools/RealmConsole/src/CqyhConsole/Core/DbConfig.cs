using System.Diagnostics;
using System.Text;
using System.Text.RegularExpressions;

namespace CqyhConsole.Core;

public sealed class MysqlIni
{
    public string BaseDir { get; init; } = "";
    public string DataDir { get; init; } = "";
    public int Port { get; init; }
    public string ErrorLog { get; init; } = "";
    public string Charset { get; init; } = "";
}

public sealed record GameDbConfig(
    string Host = "127.0.0.1",
    int Port = 33360,
    string Account = "",
    string Password = "",
    string RoleDb = "",
    string LogDb = "",
    string SourceFile = "");

public static class DbConfig
{
    public static MysqlIni? LoadMysqlIni(ConsoleSettings settings)
    {
        var path = Path.Combine(settings.RuntimeRoot, "my.ini");
        if (!File.Exists(path)) return null;
        string basedir = "", datadir = "", error = "", charset = "";
        int port = 0;
        foreach (var raw in File.ReadLines(path))
        {
            var line = raw.Trim();
            if (line.Length == 0 || line.StartsWith('#') || line.StartsWith(';')) continue;
            var eq = line.IndexOf('=');
            if (eq <= 0) continue;
            var key = line[..eq].Trim();
            var val = line[(eq + 1)..].Trim().Trim('"');
            if (key.Equals("basedir", StringComparison.OrdinalIgnoreCase)) basedir = val.Replace('/', '\\');
            else if (key.Equals("datadir", StringComparison.OrdinalIgnoreCase)) datadir = val.Replace('/', '\\');
            else if (key.Equals("port", StringComparison.OrdinalIgnoreCase)) int.TryParse(val, out port);
            else if (key.Equals("log-error", StringComparison.OrdinalIgnoreCase)) error = val.Replace('/', '\\');
            else if (key.Equals("character-set-server", StringComparison.OrdinalIgnoreCase)) charset = val;
        }
        return new MysqlIni { BaseDir = basedir, DataDir = datadir, Port = port, ErrorLog = error, Charset = charset };
    }

    public static GameDbConfig LoadGameDb(ConsoleSettings settings)
    {
        var local = Path.Combine(settings.GlobalConfig, "area_config.local.lua");
        var dbconfig = Path.Combine(settings.GlobalConfig, "dbconfig.lua");
        var cfg = new GameDbConfig();
        if (File.Exists(local))
            cfg = ReadLuaDb(local, cfg) with { SourceFile = local };
        if (File.Exists(dbconfig))
        {
            var names = ReadLuaDb(dbconfig, new GameDbConfig());
            cfg = cfg with
            {
                RoleDb = cfg.RoleDb.Length > 0 ? cfg.RoleDb : names.RoleDb,
                LogDb = cfg.LogDb.Length > 0 ? cfg.LogDb : names.LogDb,
                Account = cfg.Account.Length > 0 ? cfg.Account : names.Account,
                Password = cfg.Password.Length > 0 ? cfg.Password : names.Password,
                Host = cfg.Host.Length > 0 ? cfg.Host : names.Host,
                Port = cfg.Port != 0 && cfg.Port != 3306 ? cfg.Port : (names.Port != 0 ? names.Port : cfg.Port),
                SourceFile = (cfg.SourceFile.Length == 0 ? dbconfig : cfg.SourceFile + " + " + Path.GetFileName(dbconfig)),
            };
        }
        var ini = LoadMysqlIni(settings);
        if (ini != null && (cfg.Port == 0 || cfg.Port == 3306))
            cfg = cfg with { Port = ini.Port };
        if (cfg.Port == 0) cfg = cfg with { Port = 33360 };
        if (string.IsNullOrWhiteSpace(cfg.Host)) cfg = cfg with { Host = "127.0.0.1" };
        return cfg;
    }

    /// <summary>File defaults merged with console-private mysql overrides (host/port/user/password).</summary>
    public static GameDbConfig Effective(ConsoleSettings settings)
    {
        var file = LoadGameDb(settings);
        return file with
        {
            Host = string.IsNullOrWhiteSpace(settings.MysqlHost) ? file.Host : settings.MysqlHost.Trim(),
            Port = settings.MysqlPort > 0 ? settings.MysqlPort : file.Port,
            Account = string.IsNullOrWhiteSpace(settings.MysqlUser) ? file.Account : settings.MysqlUser.Trim(),
            Password = settings.MysqlPassword.Length > 0 ? settings.MysqlPassword : file.Password,
            SourceFile = file.SourceFile + (HasOverride(settings) ? " + console.json mysql" : ""),
        };
    }

    public static bool HasOverride(ConsoleSettings settings) =>
        !string.IsNullOrWhiteSpace(settings.MysqlHost)
        || settings.MysqlPort > 0
        || !string.IsNullOrWhiteSpace(settings.MysqlUser)
        || settings.MysqlPassword.Length > 0;

    /// <summary>Paths users edit for game DB credentials (relative to runtime root).</summary>
    public static string CredentialSourceHint(ConsoleSettings settings)
    {
        var global = string.IsNullOrWhiteSpace(settings.GlobalConfig)
            ? Path.Combine("bin", "globalconfig")
            : settings.GlobalConfig;
        var local = Path.Combine(global, "area_config.local.lua");
        var dbconfig = Path.Combine(global, "dbconfig.lua");
        return "账号密码来源：优先 " + local + "，库名常在 " + dbconfig +
               "。修改请直接编辑上述 lua；控制台「保存」默认只写 exe 旁 console.json，不会回写区服 lua。";
    }

    public static string DescribeReload(GameDbConfig file)
    {
        var role = string.IsNullOrWhiteSpace(file.RoleDb) ? "—" : file.RoleDb;
        var src = string.IsNullOrWhiteSpace(file.SourceFile) ? "未找到区服配置" : file.SourceFile;
        return "已从区服配置重载：" + file.Host + ":" + file.Port +
               " / " + (string.IsNullOrEmpty(file.Account) ? "—" : file.Account) +
               " · 角色库 " + role + "\n配置：" + src;
    }

    // initialize_new_realm.py writes DB and NS on one line. Parse only
    // DB's scalar assignments, skipping strings and commented-out fields.
    static Dictionary<string,string> LocalDb(string text)
    {
        var values=new Dictionary<string,string>();
        var tokens=Regex.Matches(text, @"--\[\[[\s\S]*?\]\]|--[^\r\n]*|""(?:\\.|[^""\\])*""|'(?:\\.|[^'\\])*'|\w+|[{}=,;]")
            .Cast<Match>().Select(m=>m.Value).Where(v=>!v.StartsWith("--")).ToArray();
        for(int i=0;i+2<tokens.Length;i++){
            if(tokens[i]!="DB" || tokens[i+1]!="=" || tokens[i+2]!="{")continue;
            for(i+=3;i+2<tokens.Length && tokens[i]!="}";i++){
                if(tokens[i+1]!="=")continue;
                var v=tokens[i+2];
                if(v.Length>=2 && (v[0]=='"' || v[0]=='\'')){
                    v=Regex.Replace(v[1..^1],@"\\([\\'""])", "$1");
                }else if(!int.TryParse(v,out _))continue;
                values[tokens[i]]=v;i+=2;
            }
            break;
        }
        return values;
    }

    static GameDbConfig ReadLuaDb(string path, GameDbConfig seed)
    {
        var fields=Path.GetFileName(path).Equals("area_config.local.lua",StringComparison.OrdinalIgnoreCase)
            ? LocalDb(File.ReadAllText(path)) : new Dictionary<string,string>();
        string S(string field, string cur)
        {
            var v = fields.Count>0 ? fields.GetValueOrDefault(field) : PortConfig.ReadLuaString(path, field);
            return string.IsNullOrEmpty(v) ? cur : v!;
        }
        int port = fields.Count>0 ? (int.TryParse(fields.GetValueOrDefault("dwDBPort"),out var localPort)?localPort:seed.Port)
            : PortConfig.ReadLuaInt(path, "dwDBPort") ?? seed.Port;
        return seed with
        {
            Host = S("szDBIPAddress", seed.Host),
            Port = port,
            Account = S("szDBAccount", seed.Account),
            Password = S("szDBPassword", seed.Password),
            RoleDb = S("szDBName", seed.RoleDb),
            LogDb = S("szLogDBName", seed.LogDb),
            SourceFile = path,
        };
    }

    public static string? FindMysqlExe(ConsoleSettings settings)
    {
        var ini = LoadMysqlIni(settings);
        if (ini != null && ini.BaseDir.Length > 0)
        {
            var candidate = Path.Combine(ini.BaseDir, "bin", "mysql.exe");
            if (File.Exists(candidate)) return candidate;
        }
        foreach (var vendor in new[]
                 {
                     Path.Combine(settings.RuntimeRoot, "vendor"),
                     Path.Combine(settings.Bin, "vendor"),
                 })
        {
            if (!Directory.Exists(vendor)) continue;
            var hit = Directory.GetFiles(vendor, "mysql.exe", SearchOption.AllDirectories)
                .OrderBy(p => p.Contains("WindowsApps", StringComparison.OrdinalIgnoreCase) ? 1 : 0)
                .FirstOrDefault();
            if (hit != null) return hit;
        }
        return null;
    }

    public static (bool Ok, string Message) TestConnection(ConsoleSettings settings, GameDbConfig? overrideCfg = null, bool mysqlProcessRunning = true)
    {
        var mysql = FindMysqlExe(settings);
        if (mysql == null) return (false, "找不到 mysql.exe（检查 my.ini basedir 或 runtime\\vendor）");
        var cfg = overrideCfg ?? Effective(settings);
        if (string.IsNullOrWhiteSpace(cfg.Host)) return (false, "MySQL 主机未填");
        if (cfg.Port is < 1 or > 65535) return (false, "MySQL 端口不合法");
        if (string.IsNullOrWhiteSpace(cfg.Account)) return (false, "MySQL 账号未填");

        // Never skip the real client probe just because inventory said "not running".
        // Port may already be served by this release's mysqld (or a junction twin) while
        // processes.json / path matching lagged — short-circuiting caused false "未运行".
        bool portListening = false;
        string? listenerPath = null;
        int? listenerPid = null;
        if (IsLoopback(cfg.Host))
        {
            try
            {
                if (Native.TcpListeners().TryGetValue(cfg.Port, out var pid))
                {
                    portListening = true;
                    listenerPid = pid;
                    listenerPath = Native.Identity(pid)?.Path;
                }
            }
            catch { /* fall through to mysql client */ }
        }

        // Password via a short-lived defaults-extra-file: MYSQL_PWD is ignored/disabled on some
        // Windows mysql builds, which surfaces as ERROR 1045 (using password: NO).
        string? pwdFile = null;
        try
        {
            if (!string.IsNullOrEmpty(cfg.Password))
            {
                pwdFile = Path.Combine(Path.GetTempPath(), "cqyh-mysql-client-" + Guid.NewGuid().ToString("N") + ".cnf");
                File.WriteAllText(pwdFile, "[client]\npassword=" + cfg.Password.Replace("\\", "\\\\") + "\n", new UTF8Encoding(false));
            }

            var info = new ProcessStartInfo(mysql)
            {
                UseShellExecute = false,
                CreateNoWindow = true,
                RedirectStandardOutput = true,
                RedirectStandardError = true,
                StandardOutputEncoding = Encoding.UTF8,
                StandardErrorEncoding = Encoding.UTF8,
            };
            if (pwdFile != null)
                info.ArgumentList.Add("--defaults-extra-file=" + pwdFile);
            // Prefer --host=/--port=/--user= so shells/clients never split 127.0.0.1 on dots.
            info.ArgumentList.Add("--host=" + cfg.Host);
            info.ArgumentList.Add("--port=" + cfg.Port.ToString());
            info.ArgumentList.Add("--user=" + cfg.Account);
            info.ArgumentList.Add("--protocol=TCP");
            info.ArgumentList.Add("--connect-timeout=5");
            info.ArgumentList.Add("-e");
            info.ArgumentList.Add("SELECT @@port, USER();");
            // Keep MYSQL_PWD as a secondary channel for older clients.
            if (!string.IsNullOrEmpty(cfg.Password))
                info.Environment["MYSQL_PWD"] = cfg.Password;

            using var p = Process.Start(info) ?? throw new InvalidOperationException("无法启动 mysql");
            var stdout = p.StandardOutput.ReadToEnd();
            var stderr = p.StandardError.ReadToEnd();
            if (!p.WaitForExit(15000))
            {
                try { p.Kill(entireProcessTree: true); } catch { }
                return (false, "mysql 连接超时（" + cfg.Host + ":" + cfg.Port + "）");
            }
            if (p.ExitCode != 0)
            {
                var err = string.IsNullOrWhiteSpace(stderr) ? "mysql 退出码 " + p.ExitCode : stderr.Trim();
                if (err.Contains("using password: NO", StringComparison.OrdinalIgnoreCase) && !string.IsNullOrEmpty(cfg.Password))
                    err += "\n（客户端未带上密码。已改用临时 cnf；若仍出现请点「从区服配置重载」后再测。）";
                err = AnnotateMysqlClientError(err, cfg, mysqlProcessRunning, portListening, listenerPid, listenerPath);
                return (false, err);
            }
            var okMsg = "连通 " + cfg.Host + ":" + cfg.Port + " · 账号 " + cfg.Account +
                        (string.IsNullOrWhiteSpace(stdout) ? "" : " · " + Regex.Replace(stdout.Trim(), @"\s+", " "));
            if (!mysqlProcessRunning && portListening)
                okMsg += "（端口已有 mysqld 在听" + (listenerPid is int lp ? " PID " + lp : "") + "，已按实测连通）";
            return (true, okMsg);
        }
        catch (Exception ex)
        {
            return (false, ex.Message);
        }
        finally
        {
            if (pwdFile != null)
            {
                try { File.Delete(pwdFile); } catch { /* ignore */ }
            }
        }
    }

    static string AnnotateMysqlClientError(
        string err, GameDbConfig cfg, bool mysqlProcessRunning, bool portListening, int? listenerPid, string? listenerPath)
    {
        // Keep the original ERROR #### line first so operators see the real code (2003/1045/2005…).
        if (err.Contains("2003", StringComparison.Ordinal) || err.Contains("10061", StringComparison.Ordinal))
        {
            if (!portListening && !mysqlProcessRunning && IsLoopback(cfg.Host))
                return err + "\n端口 " + cfg.Port + " 无监听且本区未记为运行。请先「启动对应数据库」；不要改成公网 IP。";
            if (portListening)
                return err + "\n端口 " + cfg.Port + " 有进程在听（PID " + (listenerPid?.ToString() ?? "?") +
                       (string.IsNullOrEmpty(listenerPath) ? "" : " · " + listenerPath) +
                       "），但协议握手失败——可能是僵死监听。请点「结束占用并启动」。";
            return err + (IsLoopback(cfg.Host)
                ? "\n本机库连不上时，优先在「数据库」页启动对应 MySQL；不要改成公网 IP。"
                : "\n若库在别的机器，确认 Host/防火墙/授权；玩家入口公网 IP 与 MySQL Host 不是一回事。");
        }
        if (err.Contains("1045", StringComparison.Ordinal) || err.Contains("Access denied", StringComparison.OrdinalIgnoreCase))
        {
            return err + "\n账号/密码被拒绝（1045）。请点「从区服配置重载」同步 area_config.local.lua 的 cqyh_local，" +
                   "或核对 Host=" + cfg.Host + " 端口=" + cfg.Port + " 账号=" + cfg.Account + "。";
        }
        if (err.Contains("2005", StringComparison.Ordinal) || err.Contains("Unknown MySQL server host", StringComparison.OrdinalIgnoreCase))
        {
            return err + "\n主机名解析失败。本机库请填 127.0.0.1（不要填残缺的 127 或带空格的地址）。";
        }
        if (err.Contains("2013", StringComparison.Ordinal) || err.Contains("Lost connection", StringComparison.OrdinalIgnoreCase))
        {
            return err + "\n连接中途断开。若端口被僵死进程占用，请「结束占用并启动」。";
        }
        if (portListening && !mysqlProcessRunning)
        {
            return err + "\n补充：端口 " + cfg.Port + " 有监听（PID " + (listenerPid?.ToString() ?? "?") +
                   "），但用 " + cfg.Account + " 登录失败——不是简单的「未启动」。";
        }
        return err;
    }

    public static bool IsLoopback(string host) =>
        host.Equals("127.0.0.1", StringComparison.OrdinalIgnoreCase)
        || host.Equals("localhost", StringComparison.OrdinalIgnoreCase)
        || host.Equals("::1", StringComparison.OrdinalIgnoreCase);

    public static (bool Ok, string Message, List<string[]> Rows) Query(ConsoleSettings settings, string sql, int maxRows = 200)
    {
        var mysql = FindMysqlExe(settings);
        if (mysql == null) return (false, "找不到 mysql.exe", new());
        var cfg = Effective(settings);
        if (string.IsNullOrEmpty(cfg.RoleDb)) return (false, "配置里没有角色库名", new());
        var info = new ProcessStartInfo(mysql)
        {
            UseShellExecute = false,
            CreateNoWindow = true,
            RedirectStandardOutput = true,
            RedirectStandardError = true,
            StandardOutputEncoding = Encoding.UTF8,
            StandardErrorEncoding = Encoding.UTF8,
        };
        info.ArgumentList.Add("--host=" + cfg.Host);
        info.ArgumentList.Add("--port=" + cfg.Port.ToString());
        info.ArgumentList.Add("--user=" + cfg.Account);
        info.ArgumentList.Add("--protocol=TCP");
        info.ArgumentList.Add("--connect-timeout=5");
        info.ArgumentList.Add("--batch");
        info.ArgumentList.Add("--raw");
        info.ArgumentList.Add("-N");
        info.ArgumentList.Add("-D" + cfg.RoleDb);
        info.ArgumentList.Add("-e");
        info.ArgumentList.Add(sql);
        if (!string.IsNullOrEmpty(cfg.Password))
            info.Environment["MYSQL_PWD"] = cfg.Password;
        try
        {
            using var p = Process.Start(info) ?? throw new InvalidOperationException("无法启动 mysql");
            var stdout = p.StandardOutput.ReadToEnd();
            var stderr = p.StandardError.ReadToEnd();
            if (!p.WaitForExit(20000))
            {
                try { p.Kill(entireProcessTree: true); } catch { }
                return (false, "查询超时", new());
            }
            if (p.ExitCode != 0)
                return (false, string.IsNullOrWhiteSpace(stderr) ? "mysql 退出码 " + p.ExitCode : stderr.Trim(), new());
            var rows = new List<string[]>();
            using var reader = new StringReader(stdout);
            string? line;
            while ((line = reader.ReadLine()) != null && rows.Count < maxRows)
            {
                if (line.Length == 0) continue;
                rows.Add(line.Split('\t'));
            }
            return (true, "返回 " + rows.Count + " 行", rows);
        }
        catch (Exception ex)
        {
            return (false, ex.Message, new());
        }
    }
}

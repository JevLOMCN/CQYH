using System.Text;

namespace CqyhConsole.Core;

public sealed class MysqlPreflightResult
{
    public bool CanLaunch { get; init; }
    /// <summary>Port already served by this release's healthy mysqld — treat start as adopt/success.</summary>
    public bool AlreadyHealthy { get; init; }
    public string? AdoptMessage { get; init; }
    public List<string> Blocking { get; init; } = new();
    public List<string> Warnings { get; init; } = new();
    public string ErrorLogPath { get; init; } = "";
    public string ControlMysqldPath { get; init; } = "";
    /// <summary>Configured MySQL port for this instance (my.ini / inventory).</summary>
    public int Port { get; init; }
    public string Summary =>
        AlreadyHealthy && !string.IsNullOrWhiteSpace(AdoptMessage)
            ? AdoptMessage!
            : Blocking.Count > 0
                ? string.Join("；", Blocking)
                : (Warnings.Count > 0 ? string.Join("；", Warnings) : "检查通过");
}

/// <summary>Pre-start checks and foreign/system MySQL detection for the console DB page.</summary>
public static class MysqlPreflight
{
    /// <summary>Path that stock control.py start-db launches (hard-coded vendor folder name).</summary>
    public static string ControlScriptMysqld(string runtimeRoot) =>
        Path.Combine(runtimeRoot, "vendor", "mysql-26.10.0-winx64", "bin", "mysqld.exe");

    public static MysqlPreflightResult Evaluate(MysqlInstance inst, ConsoleSettings settings, string? connectHost = null)
    {
        var blocking = new List<string>();
        var warnings = new List<string>();
        var ini = DbConfig.LoadMysqlIni(new ConsoleSettings { RuntimeRoot = inst.RuntimeRoot });
        var errorLog = !string.IsNullOrWhiteSpace(ini?.ErrorLog)
            ? ini!.ErrorLog
            : Path.Combine(inst.RuntimeRoot, "logs", "mysql-error.log");
        var controlMysqld = ControlScriptMysqld(inst.RuntimeRoot);

        if (string.IsNullOrWhiteSpace(settings.Python) || !File.Exists(settings.Python))
            blocking.Add("找不到 Python（console.json 的 python）。启动依赖 python control.py start-db");
        if (!inst.HasControl)
            blocking.Add("缺少 control.py，无法调用 start-db");
        if (!inst.HasMyIni)
            blocking.Add("缺少 runtime\\my.ini");
        if (!inst.HasEngine)
            blocking.Add("未找到发布包自带的 mysqld.exe（runtime\\vendor\\mysql-*\\bin）");
        if (!inst.HasDataDir)
            blocking.Add("datadir 不存在或未配置（常见为 release 旁 data\\mysql）");

        // control.py currently hard-codes mysql-26.10.0-winx64; warn/block if that file is missing
        // even when another mysqld was discovered via my.ini basedir.
        if (!File.Exists(controlMysqld))
        {
            if (inst.HasEngine)
            {
                blocking.Add(
                    "control.py start-db 固定启动 vendor\\mysql-26.10.0-winx64\\bin\\mysqld.exe，但该文件不存在。" +
                    "当前探测到的引擎在：" + inst.MysqldExe +
                    "。请使用完整 WS 发布包，或把 MySQL 目录改名为 mysql-26.10.0-winx64 并核对 my.ini basedir");
            }
            else
                blocking.Add("缺少 " + controlMysqld);
        }
        else if (!string.IsNullOrEmpty(inst.MysqldExe) &&
                 !string.Equals(Native.FinalPath(controlMysqld), Native.FinalPath(inst.MysqldExe), StringComparison.OrdinalIgnoreCase))
        {
            warnings.Add("my.ini basedir 与 control.py 固定路径不一致：启动仍走 " + controlMysqld);
        }

        bool alreadyHealthy = false;
        string? adoptMessage = null;
        if (inst.Running)
        {
            alreadyHealthy = true;
            adoptMessage =
                "已在运行（已接管）：端口 " + inst.Port + " 本区健康 mysqld（PID " + (inst.Pid?.ToString() ?? "?") +
                "）。不会再启动第二个实例。";
        }
        else if (inst.Port > 0)
        {
            var listeners = Native.TcpListeners();
            if (listeners.TryGetValue(inst.Port, out var pid))
            {
                var id = Native.Identity(pid);
                var path = id?.Path ?? ("PID " + pid);
                var expected = ControlScriptMysqld(inst.RuntimeRoot);
                bool sameEngine = !string.IsNullOrEmpty(id?.Path) && File.Exists(expected) &&
                    (string.Equals(Native.FinalPath(id.Value.Path), Native.FinalPath(expected), StringComparison.OrdinalIgnoreCase) ||
                     string.Equals(id.Value.Path, expected, StringComparison.OrdinalIgnoreCase) ||
                     id.Value.Path.EndsWith("mysqld.exe", StringComparison.OrdinalIgnoreCase));
                if (sameEngine)
                {
                    alreadyHealthy = true;
                    adoptMessage =
                        "已在运行（已接管）：端口 " + inst.Port + " 由 mysqld PID " + pid +
                        " 监听（" + path + "）。不会再启动第二个实例。";
                }
                else
                {
                    blocking.Add(
                        "端口 " + inst.Port + " 已被占用：" + path + "（PID " + pid + "）。" +
                        "请点「结束占用并启动」，或在任务管理器结束该 PID，或改 my.ini port。" +
                        "不要再启第二个 mysqld。");
                }
            }
        }

        var lockFile = Path.Combine(inst.RuntimeRoot, "control.lock");
        // Soft note only: lock may exist while idle; control.py uses non-blocking lock.
        if (File.Exists(Path.Combine(inst.RuntimeRoot, "ws-lifecycle.lock")))
            warnings.Add("存在 ws-lifecycle.lock，若刚有启停未结束请稍后再试");

        if (!string.IsNullOrWhiteSpace(connectHost) && !DbConfig.IsLoopback(connectHost.Trim()))
        {
            warnings.Add(
                "连接主机是 " + connectHost.Trim() +
                "（公网/非本机）。发布包 MySQL 默认 bind-address=127.0.0.1，启动成功后用公网 IP 测试也会失败。" +
                "请改回 127.0.0.1 再测，不要把玩家入口公网 IP 填进 MySQL Host");
        }

        foreach (var pathTip in MysqlIniFix.DiagnosePaths(inst.RuntimeRoot))
            warnings.Add(pathTip);

        var share = string.IsNullOrEmpty(inst.Basedir) ? null : Path.Combine(inst.Basedir, "share");
        if (!string.IsNullOrEmpty(share) && !Directory.Exists(share))
            blocking.Add("MySQL basedir 缺 share 目录（vendor 拷贝不全）：" + share);

        foreach (var foreign in DetectForeignMysql())
            warnings.Add(foreign);

        // Healthy adopt does not require launching; other blockers still apply only when we would start.
        return new MysqlPreflightResult
        {
            CanLaunch = alreadyHealthy || blocking.Count == 0,
            AlreadyHealthy = alreadyHealthy,
            AdoptMessage = adoptMessage,
            Blocking = alreadyHealthy ? new List<string>() : blocking,
            Warnings = warnings,
            ErrorLogPath = errorLog,
            ControlMysqldPath = controlMysqld,
            Port = inst.Port > 0 ? inst.Port : (ini?.Port > 0 ? ini.Port : 0),
        };
    }

    public static List<string> DetectForeignMysql()
    {
        var tips = new List<string>();
        try
        {
            var listeners = Native.TcpListeners();
            if (listeners.TryGetValue(3306, out var pid))
            {
                var id = Native.Identity(pid);
                tips.Add(
                    "端口 3306 有监听（" + (id?.Path ?? ("PID " + pid)) + "）。" +
                    "这是常见的系统/独立 MySQL，与开区发布包库（常 33360）不是同一套。" +
                    "系统库跑着也不能代替「启动对应数据库」；开服请启发布包 vendor 内 mysqld");
            }
        }
        catch { }

        foreach (var root in new[]
                 {
                     Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles), "MySQL"),
                     Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFilesX86), "MySQL"),
                 })
        {
            if (Directory.Exists(root))
            {
                tips.Add("检测到安装目录 " + root + "。系统安装的 MySQL 不能直接当本区库用；请启动发布包 runtime\\vendor\\mysql-*（端口见 my.ini，常 33360）");
                break;
            }
        }

        return tips.Distinct(StringComparer.OrdinalIgnoreCase).Take(4).ToList();
    }

    public static string ReadErrorLogTail(string path, int maxLines = 40)
    {
        if (string.IsNullOrWhiteSpace(path) || !File.Exists(path))
            return "（尚无错误日志文件：" + path + "）";
        try
        {
            using var fs = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite);
            using var reader = new StreamReader(fs, Encoding.UTF8, detectEncodingFromByteOrderMarks: true);
            var lines = new List<string>();
            while (reader.ReadLine() is { } line)
            {
                lines.Add(line);
                if (lines.Count > 4000) lines.RemoveRange(0, 1000);
            }
            if (lines.Count == 0) return "（错误日志为空：" + path + "）";
            var take = Math.Min(maxLines, lines.Count);
            return string.Join(Environment.NewLine, lines.Skip(lines.Count - take));
        }
        catch (Exception ex)
        {
            return "读取错误日志失败：" + ex.Message;
        }
    }

    /// <summary>
    /// True only when THIS start-db attempt became ready and then received root SHUTDOWN.
    /// Stale SHUTDOWN lines from older sessions must not poison a later "Port did not open" failure.
    /// </summary>
    public static bool CurrentAttemptHadRootShutdown(string errorLogPath, string? output = null)
    {
        var text = output ?? "";
        if (text.Contains("NOT appended by this attempt", StringComparison.OrdinalIgnoreCase) ||
            text.Contains("STALE mysql-error.log", StringComparison.OrdinalIgnoreCase) ||
            text.Contains("did not append mysql-error.log", StringComparison.OrdinalIgnoreCase))
            return false;

        // Prefer explicit THIS-attempt new lines from patched control.py.
        var attemptSlice = ExtractThisAttemptLog(text);
        if (attemptSlice != null)
        {
            return attemptSlice.Contains("Received SHUTDOWN from user root", StringComparison.OrdinalIgnoreCase)
                   && attemptSlice.Contains("ready for connections", StringComparison.OrdinalIgnoreCase);
        }

        if (text.Contains("control.py stop", StringComparison.OrdinalIgnoreCase) &&
            text.Contains("SHUTDOWN", StringComparison.OrdinalIgnoreCase))
            return true;
        if (text.Contains("opened port", StringComparison.OrdinalIgnoreCase) &&
            text.Contains("then dropped", StringComparison.OrdinalIgnoreCase))
            return true;

        // Only trust error-log SHUTDOWN when the launched PID from stdout appears in that log slice.
        var launchedPid = ExtractStartedMysqlPid(text);
        var recent = ReadRecentStartupAttempt(errorLogPath, launchedPid);
        if (string.IsNullOrEmpty(recent)) return false;
        if (launchedPid is int pid &&
            !recent.Contains("starting as process " + pid, StringComparison.OrdinalIgnoreCase) &&
            !recent.Contains("process " + pid, StringComparison.OrdinalIgnoreCase))
            return false;
        return recent.Contains("Received SHUTDOWN from user root", StringComparison.OrdinalIgnoreCase)
               && recent.Contains("ready for connections", StringComparison.OrdinalIgnoreCase);
    }

    public static int? ExtractStartedMysqlPid(string output)
    {
        if (string.IsNullOrEmpty(output)) return null;
        // Started mysql: PID 9124
        var marker = "Started mysql: PID ";
        int at = output.LastIndexOf(marker, StringComparison.OrdinalIgnoreCase);
        if (at < 0) return null;
        at += marker.Length;
        int end = at;
        while (end < output.Length && char.IsDigit(output[end])) end++;
        return int.TryParse(output[at..end], out var pid) ? pid : null;
    }

    public static string? ExtractThisAttemptLog(string output)
    {
        if (string.IsNullOrEmpty(output)) return null;
        const string begin = "----- mysql-error.log NEW lines this attempt";
        const string end = "----- end NEW lines -----";
        int a = output.LastIndexOf(begin, StringComparison.OrdinalIgnoreCase);
        if (a < 0) return null;
        int b = output.IndexOf(end, a, StringComparison.OrdinalIgnoreCase);
        if (b < 0) return output[a..];
        return output[a..b];
    }

    public static string ReadRecentStartupAttempt(string path, int? requiredPid = null)
    {
        if (string.IsNullOrWhiteSpace(path) || !File.Exists(path)) return "";
        try
        {
            using var fs = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite);
            using var reader = new StreamReader(fs, Encoding.UTF8, detectEncodingFromByteOrderMarks: true);
            var lines = new List<string>();
            while (reader.ReadLine() is { } line)
            {
                lines.Add(line);
                if (lines.Count > 8000) lines.RemoveRange(0, 2000);
            }
            int start = -1;
            for (int i = 0; i < lines.Count; i++)
            {
                if (requiredPid is int pid)
                {
                    if (lines[i].Contains("starting as process " + pid, StringComparison.OrdinalIgnoreCase))
                        start = i;
                }
                else if (lines[i].Contains("starting as process", StringComparison.OrdinalIgnoreCase) ||
                         lines[i].Contains("MySQL Server - start.", StringComparison.OrdinalIgnoreCase))
                    start = i;
            }
            if (start < 0) return "";
            return string.Join(Environment.NewLine, lines.Skip(start));
        }
        catch
        {
            return "";
        }
    }

    static string PortLabel(MysqlPreflightResult preflight, string output)
    {
        if (preflight.Port is > 0 and <= 65535) return preflight.Port.ToString();
        var m = System.Text.RegularExpressions.Regex.Match(
            output ?? "",
            @"port:\s*(\d{2,5})|端口\s*(\d{2,5})|on port:\s*(\d{2,5})",
            System.Text.RegularExpressions.RegexOptions.IgnoreCase);
        if (m.Success)
        {
            for (int g = 1; g <= m.Groups.Count; g++)
                if (m.Groups[g].Success && int.TryParse(m.Groups[g].Value, out var p) && p is > 0 and <= 65535)
                    return p.ToString();
        }
        return "当前 my.ini 端口";
    }

    public static string TranslateFailure(string output, MysqlPreflightResult preflight)
    {
        var text = output ?? "";
        var port = PortLabel(preflight, text);
        if (text.Contains("NOT appended by this attempt", StringComparison.OrdinalIgnoreCase) ||
            text.Contains("STALE mysql-error.log", StringComparison.OrdinalIgnoreCase) ||
            text.Contains("did not append mysql-error.log", StringComparison.OrdinalIgnoreCase))
        {
            var pid = ExtractStartedMysqlPid(text);
            return "本次 start-db 没有往 mysql-error.log 追加任何新行" +
                   (pid is int p ? "（已启动过 PID " + p + "）" : "") +
                   "。控制台以前会把旧会话的 ready→root SHUTDOWN 误当成这次失败原因。" +
                   "请看启动输出里标注 STALE 的说明；真正原因通常是：进程秒退、log-error 指错、datadir 被占用、或端口探测与进程不同步。" +
                   "\n错误日志：" + preflight.ErrorLogPath;
        }
        if (CurrentAttemptHadRootShutdown(preflight.ErrorLogPath, text))
        {
            var audit = Path.Combine(Path.GetDirectoryName(preflight.ErrorLogPath) ?? "", "mysql-stop-audit.log");
            var auditTail = File.Exists(audit) ? ReadErrorLogTail(audit, 3) : "";
            return "MySQL 本次启动曾经 ready，但随后被 root 正常 SHUTDOWN。" +
                   "这是 control.py stop / ws_runtime stop / 开关页「正常停止」（mysqladmin root），不是 start-db 自己关的。" +
                   "请只在「数据库」页启库；启好后不要点「正常停止」，也不要并行跑关闭脚本。" +
                   (string.IsNullOrWhiteSpace(auditTail) ? "" : "\n停库审计：\n" + auditTail) +
                   "\n错误日志：" + preflight.ErrorLogPath;
        }
        if (text.Contains("Port ", StringComparison.OrdinalIgnoreCase) &&
            text.Contains("did not open", StringComparison.OrdinalIgnoreCase))
        {
            return "MySQL 未能在时限内打开端口 " + port + "。常见原因：my.ini 的 basedir/datadir 仍指向旧盘符（拷到 C:\\CQYH2 后未对齐）、vendor 缺 share、datadir 损坏/被占用、缺 VC++、权限不足。" +
                   "请优先看启动输出里「THIS attempt / NEW lines」；若只有 STALE 旧日志，说明这次根本没写入 error log。" +
                   "\n错误日志：" + preflight.ErrorLogPath;
        }
        if (text.Contains("exited before opening port", StringComparison.OrdinalIgnoreCase) ||
            text.Contains("failed to stay up", StringComparison.OrdinalIgnoreCase))
        {
            return "mysqld 启动后很快退出。请查看下方自动附带的「本次」mysql-error.log；并确认 data\\mysql 与 vendor\\mysql-26.10.0-winx64\\share 完整、端口 "
                   + port + " 未被其它实例占用。";
        }
        if (text.Contains("Can't find error-message file", StringComparison.OrdinalIgnoreCase) ||
            text.Contains("Missing data directory for ICU", StringComparison.OrdinalIgnoreCase) ||
            text.Contains("errmsg.sys", StringComparison.OrdinalIgnoreCase))
        {
            return "my.ini 的 basedir 写成了 Windows 反斜杠，MySQL 把路径里的 \\r 当成回车，把 runtime 截成「…v2」换行「untime\\…」，" +
                   "于是找不到 share\\english\\errmsg.sys 与 ICU 目录。请点「校正 my.ini 路径」（会改成 C:/.../runtime/... 正斜杠），再启动。" +
                   "若同时提示 Bind on TCP/IP port / " + port + "：先确认是否已有本区健康 mysqld（有则直接采纳），否则结束占用进程或改端口。" +
                   "\n错误日志：" + preflight.ErrorLogPath;
        }
        if (text.Contains("basedir does not exist", StringComparison.OrdinalIgnoreCase) ||
            text.Contains("datadir does not exist", StringComparison.OrdinalIgnoreCase) ||
            text.Contains("missing share", StringComparison.OrdinalIgnoreCase))
        {
            return "my.ini 路径或 vendor 不完整。请点「校正 my.ini 路径」（强制正斜杠），或从完整 WS 发布包重拷 runtime\\vendor\\mysql-26.10.0-winx64 与 data\\mysql。";
        }
        if (text.Contains("Bind on TCP/IP port", StringComparison.OrdinalIgnoreCase) ||
            (text.Contains("Do you already have another mysqld", StringComparison.OrdinalIgnoreCase)))
        {
            return "端口 " + port + " 已被占用（双开自撞或外部实例）。若占用进程是本区 vendor\\mysqld 且能连上：应视为已启动成功/已接管，勿再启第二个；" +
                   "若是僵死/其它实例：结束该 PID，或改 my.ini port 后校正路径再启。" +
                   "\n错误日志：" + preflight.ErrorLogPath;
        }
        if (text.Contains("Another start/stop", StringComparison.OrdinalIgnoreCase))
            return "另一个启停命令正在执行（control.lock）。请等待结束后再点启动。";
        if (text.Contains("WinError 2", StringComparison.OrdinalIgnoreCase) ||
            text.Contains("找不到指定的文件", StringComparison.Ordinal) ||
            text.Contains("The system cannot find the file", StringComparison.OrdinalIgnoreCase))
        {
            return "找不到 mysqld.exe。请确认存在：" + preflight.ControlMysqldPath;
        }
        if (text.Contains("Access is denied", StringComparison.OrdinalIgnoreCase) ||
            text.Contains("拒绝访问", StringComparison.Ordinal))
            return "权限不足，无法启动 mysqld。请用有权限的管理员账号运行控制台后再试。";
        return string.IsNullOrWhiteSpace(text) ? "启动失败（无输出）。请查看 " + preflight.ErrorLogPath : text.Trim();
    }
}

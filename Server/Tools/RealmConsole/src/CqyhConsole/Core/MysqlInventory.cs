namespace CqyhConsole.Core;

public sealed class MysqlInstance
{
    public required string Id { get; init; }
    public required string Label { get; init; }
    public required string RuntimeRoot { get; init; }
    public string Basedir { get; init; } = "";
    public string Datadir { get; init; } = "";
    public string MysqldExe { get; init; } = "";
    public string MysqlExe { get; init; } = "";
    public string MyIni { get; init; } = "";
    public string ControlPy { get; init; } = "";
    public int Port { get; init; }
    public string RoleDb { get; init; } = "";
    public string LogDb { get; init; } = "";
    public bool HasEngine { get; init; }
    public bool HasDataDir { get; init; }
    public bool HasMyIni { get; init; }
    public bool HasControl { get; init; }
    public bool IsCurrentRuntime { get; init; }
    public bool Running { get; init; }
    public int? Pid { get; init; }
    public string InstallHint { get; init; } = "";

    public string StatusText => !HasEngine
        ? "未检测到数据库"
        : !HasMyIni
            ? "缺 my.ini"
            : !HasDataDir
                ? "缺 datadir"
                : Running
                    ? "运行中" + (Pid is int p ? " PID " + p : "")
                    : "未运行";

    public bool CanStart => HasEngine && HasMyIni && HasDataDir && HasControl && !Running;
}

/// <summary>Discovers MySQL instances under the console's current runtime and nearby release packages.</summary>
public static class MysqlInventory
{
    public static List<MysqlInstance> Discover(ConsoleSettings settings, RuntimeSnapshot? snapshot = null)
    {
        var list = new List<MysqlInstance>();
        var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var current = ConsoleSettings.Normalize(settings.RuntimeRoot);

        void AddRoot(string? root, string label)
        {
            if (string.IsNullOrWhiteSpace(root) || !Directory.Exists(root)) return;
            var full = ConsoleSettings.Normalize(root);
            if (!seen.Add(full)) return;
            list.Add(Inspect(full, label, snapshot, isCurrent: string.Equals(full, current, StringComparison.OrdinalIgnoreCase)));
        }

        AddRoot(settings.RuntimeRoot, "当前 runtime");
        if (!string.IsNullOrWhiteSpace(settings.ReleaseRoot))
            AddRoot(Path.Combine(settings.ReleaseRoot, "runtime"), "release\\runtime");
        foreach (var p in settings.ProtectedRuntimeRoots)
            AddRoot(p, "受保护 runtime");

        try
        {
            var parent = Directory.GetParent(settings.RuntimeRoot)?.Parent
                         ?? Directory.GetParent(settings.RuntimeRoot);
            if (parent is { Exists: true })
            {
                foreach (var dir in parent.EnumerateDirectories("ws-release-*").Take(8))
                    AddRoot(Path.Combine(dir.FullName, "runtime"), dir.Name + "\\runtime");
            }
        }
        catch
        {
            // ignore sibling scan failures
        }

        return list;
    }

    public static MysqlInstance Inspect(
        string runtimeRoot,
        string label,
        RuntimeSnapshot? snapshot = null,
        bool isCurrent = false)
    {
        var probe = new ConsoleSettings { RuntimeRoot = runtimeRoot };
        var ini = DbConfig.LoadMysqlIni(probe);
        var db = DbConfig.LoadGameDb(probe);
        var mysqld = FindMysqld(probe, ini) ?? "";
        var mysql = DbConfig.FindMysqlExe(probe) ?? "";
        var myIni = Path.Combine(runtimeRoot, "my.ini");
        var control = Path.Combine(runtimeRoot, "control.py");
        int port = ini is { Port: > 0 } ? ini.Port : (db.Port > 0 ? db.Port : 33360);

        bool running = false;
        int? pid = null;
        if (isCurrent && snapshot?["mysql"] is { Alive: true, Pid: int snapPid })
        {
            running = true;
            pid = snapPid;
        }
        else
            running = IsMysqldRunning(runtimeRoot, mysqld, port, out pid);

        bool hasEngine = mysqld.Length > 0 && File.Exists(mysqld);
        bool hasIni = File.Exists(myIni);
        bool hasData = !string.IsNullOrWhiteSpace(ini?.DataDir) && Directory.Exists(ini.DataDir);
        bool hasControl = File.Exists(control);

        string hint = "";
        if (!hasEngine)
        {
            hint = "未检测到数据库，请安装。" +
                   "请确认发布包含 runtime\\vendor\\mysql-*-winx64\\bin\\mysqld.exe，" +
                   "或把完整 vendor MySQL 拷到当前 runtime\\vendor，并核对 my.ini 的 basedir。";
        }
        else if (!hasIni)
            hint = "找到了 mysqld，但缺少 runtime\\my.ini。请从已验收 release 包复制 my.ini，并改 basedir/datadir。";
        else if (!hasData)
            hint = "缺少 datadir（常见为 release 旁 data\\mysql）。请冷拷贝验收/现网数据目录，或按发布文档准备数据库后再启动。";
        else if (!hasControl)
            hint = "缺少 control.py，无法用「启动对应数据库」。请使用完整 WS 发布包中的 runtime。";

        return new MysqlInstance
        {
            Id = ConsoleSettings.Normalize(runtimeRoot),
            Label = label,
            RuntimeRoot = runtimeRoot,
            Basedir = ini?.BaseDir is { Length: > 0 } b
                ? b
                : (mysqld.Length > 0 ? Path.GetDirectoryName(Path.GetDirectoryName(mysqld)) ?? "" : ""),
            Datadir = ini?.DataDir ?? "",
            MysqldExe = mysqld,
            MysqlExe = mysql,
            MyIni = myIni,
            ControlPy = control,
            Port = port,
            RoleDb = db.RoleDb,
            LogDb = db.LogDb,
            HasEngine = hasEngine,
            HasDataDir = hasData,
            HasMyIni = hasIni,
            HasControl = hasControl,
            IsCurrentRuntime = isCurrent,
            Running = running,
            Pid = pid,
            InstallHint = hint,
        };
    }

    public static string? FindMysqld(ConsoleSettings settings, MysqlIni? ini = null)
    {
        ini ??= DbConfig.LoadMysqlIni(settings);
        if (ini != null && ini.BaseDir.Length > 0)
        {
            var candidate = Path.Combine(ini.BaseDir, "bin", "mysqld.exe");
            if (File.Exists(candidate)) return candidate;
        }
        foreach (var vendor in new[]
                 {
                     Path.Combine(settings.RuntimeRoot, "vendor"),
                     Path.Combine(settings.Bin, "vendor"),
                 })
        {
            if (!Directory.Exists(vendor)) continue;
            var hit = Directory.GetFiles(vendor, "mysqld.exe", SearchOption.AllDirectories).FirstOrDefault();
            if (hit != null) return hit;
        }
        return null;
    }

    public static bool IsInstalledEnough(IReadOnlyList<MysqlInstance> items) =>
        items.Any(i => i.HasEngine && i.HasMyIni);

    static bool IsMysqldRunning(string runtimeRoot, string mysqldExe, int port, out int? pid)
    {
        pid = null;
        try
        {
            var procPath = Path.Combine(runtimeRoot, "processes.json");
            if (File.Exists(procPath))
            {
                using var doc = System.Text.Json.JsonDocument.Parse(File.ReadAllText(procPath));
                if (doc.RootElement.TryGetProperty("processes", out var processes) &&
                    processes.TryGetProperty("mysql", out var mysql) &&
                    mysql.TryGetProperty("pid", out var p) && p.TryGetInt32(out var pidVal))
                {
                    var id = Native.Identity(pidVal);
                    // Require mysqld identity (FinalPath so C:\CQYH2 junction == D:\1.05\releases).
                    if (id != null &&
                        (string.IsNullOrEmpty(mysqldExe) ||
                         string.Equals(Native.FinalPath(id.Value.Path), Native.FinalPath(mysqldExe), StringComparison.OrdinalIgnoreCase) ||
                         id.Value.Path.EndsWith("mysqld.exe", StringComparison.OrdinalIgnoreCase)))
                    {
                        pid = pidVal;
                        return true;
                    }
                }
            }
        }
        catch
        {
            // ignore corrupt processes.json
        }

        if (port > 0)
        {
            var listeners = Native.TcpListeners();
            if (listeners.TryGetValue(port, out var listenerPid))
            {
                var id = Native.Identity(listenerPid);
                // Any live mysqld on this instance's port counts as running. Path may differ when
                // C:\CQYH2 is a junction to D:\1.05\releases\... or another copy shares 33360.
                if (id != null && id.Value.Path.EndsWith("mysqld.exe", StringComparison.OrdinalIgnoreCase))
                {
                    pid = listenerPid;
                    return true;
                }
                // Listener exists but identity failed (permissions / zombie) — still surface the PID.
                if (id == null)
                {
                    pid = listenerPid;
                    return false;
                }
            }
        }
        return false;
    }
}

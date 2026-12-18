using System.Text;
using System.Text.Json;

namespace CqyhConsole.Core;

public enum SvcState { Down, Wait, Ready, Bad }

public enum ZonePhase { Stop, Wait, Run, Bad }

public sealed record ServiceDef(string Key, string Window, string Duty, string LogPrefix, string LogDir, bool Shared, bool Core);

public sealed class ServiceStatus
{
    public required ServiceDef Def { get; init; }
    public int? Pid { get; init; }
    public bool Recorded { get; init; }
    public bool Alive { get; init; }
    public SvcState State { get; set; }
    public List<int> ListenPorts { get; } = new();
    public string? LogFile { get; set; }
    public string LastLine { get; set; } = "";
}

public sealed class RuntimeSnapshot
{
    public DateTime Taken { get; init; } = DateTime.Now;
    public string AreaName { get; init; } = "";
    public int AreaId { get; init; }
    public ZonePhase Phase { get; set; }
    public string PhaseDetail { get; set; } = "";
    public bool GameReady { get; set; }
    public List<ServiceStatus> Services { get; } = new();
    public Dictionary<int, int> Listeners { get; init; } = new();
    public Dictionary<int, int> Parents { get; init; } = new();

    /// <summary>True when the listener is the service itself or a process it started directly.</summary>
    public bool OwnedBy(ServiceStatus service, int listenerPid) =>
        service.Alive && service.Pid is int pid &&
        (listenerPid == pid || (Parents.TryGetValue(listenerPid, out var parent) && parent == pid));
    public List<PortEntry> Ports { get; init; } = new();
    public RuntimeLayout? Layout { get; init; }
    public string? Error { get; init; }

    public ServiceStatus? this[string key] => Services.FirstOrDefault(s => s.Def.Key == key);
}

public static class RuntimeStatus
{
    static readonly Dictionary<string, GameReadyTracker> GameReadyByRuntime = new(StringComparer.OrdinalIgnoreCase);
    public static readonly ServiceDef[] Services =
    {
        new("guardserver", "Guard", "监督进程，负责拉起各服务和经它正常退出存档", "guard_server", @"_GUARD\log", false, false),
        new("balanceserver", "Balance", "玩家第一个连接，告诉客户端 Gate 地址", "balance_server", "log", false, true),
        new("loginserver", "Login", "校验账号，本区独立一份", "login_server", "log", false, true),
        new("manageserver", "Manage", "场景和 Game 的路由，选角时定位角色所在 Game", "manager_server", "log", false, true),
        new("dbserver", "DB", "角色列表和存档", "db_server", "log", false, true),
        new("gateserver", "Gate", "客户端玩法连接，转发 Game", "gate_server", "log", false, true),
        new("gameserver", "Game", "世界、战斗、爆率、NPC", "game_server", "log", false, true),
        new("account", "账号服", "WsAccountServer：客户端登录、票据校验、职业显示", "", "", false, false),
        new("nameserver", "NameServer", "角色名查重，全机共用", "name_server", "log", true, false),
        new("certserver", "CertServer", "各区启动时取数学表，全机共用", "cert_server", "log", true, false),
        new("mysql", "MySQL", "角色库和日志库", "", "", true, false),
    };

    public static RuntimeSnapshot Take(ConsoleSettings settings, bool lifecycleBusy)
    {
        try { return TakeCore(settings, lifecycleBusy); }
        catch (Exception ex)
        {
            return new RuntimeSnapshot { Phase = ZonePhase.Bad, PhaseDetail = "读取状态失败", Error = ex.Message };
        }
    }

    static RuntimeSnapshot TakeCore(ConsoleSettings settings, bool lifecycleBusy)
    {
        var commonConfig = Path.Combine(settings.GlobalConfig, "commonconfig.lua");
        var layout = RuntimeLayout.Load(settings);
        var listeners = Native.TcpListeners();
        var ports = PortConfig.Load(settings, layout);

        using var processesDoc = ReadJson(Path.Combine(settings.RuntimeRoot, "processes.json"));
        using var accountDoc = ReadJson(Path.Combine(settings.RuntimeRoot, "ws-account-process.json"));
        var processes = processesDoc != null && processesDoc.RootElement.TryGetProperty("processes", out var p) ? p : default;
        double started = processesDoc != null && processesDoc.RootElement.TryGetProperty("started", out var st) && st.TryGetDouble(out var sv) ? sv : 0;

        bool gameReady = false;
        var snap = new RuntimeSnapshot
        {
            AreaName = PortConfig.ReadLuaString(commonConfig, "szAreaName") ?? "未命名区服",
            AreaId = PortConfig.ReadLuaInt(commonConfig, "nAreaID") ?? 0,
            Listeners = listeners,
            Parents = Native.ParentPids(),
            Ports = ports,
            Layout = layout,
        };

        foreach (var def in Services)
        {
            int? pid = null;
            bool recorded = false, alive = false;
            if (def.Key == "account")
            {
                if (accountDoc != null)
                {
                    recorded = true;
                    pid = accountDoc.RootElement.TryGetProperty("pid", out var ap) && ap.TryGetInt32(out var apv) ? apv : null;
                    alive = pid is int a && accountDoc.RootElement.TryGetProperty("identity", out var aid) && Matches(a, aid);
                }
            }
            else if (processes.ValueKind == JsonValueKind.Object && processes.TryGetProperty(def.Key, out var rec))
            {
                recorded = true;
                pid = rec.TryGetProperty("pid", out var pp) && pp.TryGetInt32(out var ppv) ? ppv : null;
                alive = pid is int a && rec.TryGetProperty("identity", out var id) && Matches(a, id);
            }

            var status = new ServiceStatus { Def = def, Pid = pid, Recorded = recorded, Alive = alive };
            if (alive)
                status.ListenPorts.AddRange(listeners.Where(kv => snap.OwnedBy(status, kv.Value)).Select(kv => kv.Key).OrderBy(x => x));

            if (pid is int logPid && def.LogPrefix.Length > 0)
                status.LogFile = LogFiles.Find(settings, def, logPid);
            else if (def.Key == "account")
                status.LogFile = Path.Combine(settings.RuntimeRoot, "logs", "ws-account-stdout.log");
            else if (def.Key == "mysql")
                status.LogFile = MysqlErrorLog(settings);

            if (status.LogFile != null && File.Exists(status.LogFile))
                status.LastLine = LogFiles.LastLine(status.LogFile);

            if (def.Key == "gameserver")
            {
                lock (GameReadyByRuntime)
                {
                    var key = Path.GetFullPath(settings.RuntimeRoot);
                    if (!alive) GameReadyByRuntime.Remove(key);
                    else if (pid is int gamePid && processes.TryGetProperty(def.Key, out var gameRecord))
                    {
                        if (!GameReadyByRuntime.TryGetValue(key, out var tracker))
                            GameReadyByRuntime[key] = tracker = new GameReadyTracker();
                        // Matches above has already verified image path and creation time (PID reuse safe).
                        var identity = gamePid + ":" + gameRecord.GetProperty("identity").GetRawText();
                        gameReady = tracker.Check(identity, LogFiles.FindAll(settings, def, gamePid), started);
                    }
                }
            }

            status.State = alive ? SvcState.Ready : SvcState.Down;
            snap.Services.Add(status);
        }

        var core = snap.Services.Where(s => s.Def.Core).ToList();
        int coreAlive = core.Count(s => s.Alive);
        if (coreAlive == core.Count && !gameReady && snap["gameserver"] is { } g)
            g.State = SvcState.Wait;

        if (coreAlive == 0)
        {
            snap.Phase = lifecycleBusy ? ZonePhase.Wait : ZonePhase.Stop;
            snap.PhaseDetail = lifecycleBusy ? "启动或停止中" : "已停止";
        }
        else if (coreAlive < core.Count)
        {
            foreach (var s in core.Where(s => !s.Alive && s.Recorded)) s.State = lifecycleBusy ? SvcState.Wait : SvcState.Bad;
            snap.Phase = lifecycleBusy ? ZonePhase.Wait : ZonePhase.Bad;
            snap.PhaseDetail = lifecycleBusy
                ? "启动或停止中"
                : "异常：" + string.Join("、", core.Where(s => !s.Alive).Select(s => s.Def.Window)) + " 已退出";
        }
        else if (!gameReady || lifecycleBusy)
        {
            snap.Phase = ZonePhase.Wait;
            snap.PhaseDetail = "进程已起，等待 Game 报告 all servers are ready";
        }
        else
        {
            snap.Phase = ZonePhase.Run;
            snap.PhaseDetail = "运行中";
        }
        snap.GameReady = gameReady;
        return snap;
    }

    static bool Matches(int pid, JsonElement identity)
    {
        if (identity.ValueKind != JsonValueKind.Object) return false;
        var current = Native.Identity(pid);
        if (current is not ProcessIdentity c) return false;
        var path = identity.TryGetProperty("path", out var pv) ? pv.GetString() ?? "" : "";
        ulong created = identity.TryGetProperty("created", out var cv) && cv.TryGetUInt64(out var x) ? x : 0;
        return string.Equals(Native.FinalPath(path), c.Path, StringComparison.OrdinalIgnoreCase) && created == c.Created;
    }

    static JsonDocument? ReadJson(string path)
    {
        if (!File.Exists(path)) return null;
        try
        {
            using var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);
            using var reader = new StreamReader(stream, Encoding.UTF8, true);
            return JsonDocument.Parse(reader.ReadToEnd());
        }
        catch (JsonException) { return null; }
        catch (IOException) { return null; }
    }

    static string? MysqlErrorLog(ConsoleSettings settings)
    {
        var ini = Path.Combine(settings.RuntimeRoot, "my.ini");
        if (!File.Exists(ini)) return null;
        foreach (var line in File.ReadLines(ini))
        {
            var t = line.Trim();
            if (t.StartsWith("log-error", StringComparison.OrdinalIgnoreCase) && t.Contains('='))
                return t[(t.IndexOf('=') + 1)..].Trim().Replace('/', '\\');
        }
        return null;
    }
}

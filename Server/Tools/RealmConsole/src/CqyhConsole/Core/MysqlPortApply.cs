using System.Text;

namespace CqyhConsole.Core;

/// <summary>
/// Applies a new MySQL listen/client port across my.ini, area_config.local.lua, dbconfig.lua, and console.json.
/// </summary>
public static class MysqlPortApply
{
    public const int SuggestedAlternate = 33361;

    static readonly string[] AreaLuaPortFields =
    {
        "dwDBPort", "dwLogDBPort", "dwSlaverDBPort", "dwSlaverLogDBPort",
    };

    static readonly string[] DbConfigLuaPortFields =
    {
        "dwDBPort", "dwLogDBPort", "dwSlaverDBPort", "dwSlaverLogDBPort",
    };

    public sealed class Result
    {
        public bool Ok { get; init; }
        public string Message { get; init; } = "";
        public List<string> Changes { get; init; } = new();
        public int OldPort { get; init; }
        public int NewPort { get; init; }
        public bool OldPortStillListening { get; init; }
        public bool NewPortFree { get; init; }
    }

    public static int ReadCurrentPort(string runtimeRoot)
    {
        var ini = DbConfig.LoadMysqlIni(new ConsoleSettings { RuntimeRoot = runtimeRoot });
        if (ini is { Port: > 0 }) return ini.Port;
        var probe = new ConsoleSettings { RuntimeRoot = runtimeRoot };
        var file = DbConfig.LoadGameDb(probe);
        return file.Port > 0 ? file.Port : 33360;
    }

    public static bool IsPortListening(int port)
    {
        if (port is < 1 or > 65535) return false;
        try { return Native.TcpListeners().ContainsKey(port); }
        catch { return false; }
    }

    public static bool IsMysqldListening(int port)
    {
        if (port is < 1 or > 65535) return false;
        try
        {
            if (!Native.TcpListeners().TryGetValue(port, out var pid)) return false;
            var id = Native.Identity(pid);
            return id != null && id.Value.Path.EndsWith("mysqld.exe", StringComparison.OrdinalIgnoreCase);
        }
        catch { return false; }
    }

    /// <summary>First free TCP port at or above <paramref name="start"/> (cap +200).</summary>
    public static int FindFreePortNear(int start = SuggestedAlternate)
    {
        start = Math.Clamp(start, 1, 65535);
        Dictionary<int, int> listeners;
        try { listeners = Native.TcpListeners(); }
        catch { return start; }
        for (int p = start; p <= Math.Min(65535, start + 200); p++)
        {
            if (!listeners.ContainsKey(p)) return p;
        }
        return start;
    }

    /// <summary>
    /// Writes port into my.ini + lua configs. Does not touch console.json (caller uses SetMysqlOverride).
    /// Safe to call off the UI thread.
    /// </summary>
    public static Result ApplyToRuntime(string runtimeRoot, int newPort)
    {
        var changes = new List<string>();
        if (string.IsNullOrWhiteSpace(runtimeRoot) || !Directory.Exists(runtimeRoot))
            return Fail("运行目录不存在：" + runtimeRoot, 0, newPort, changes);
        if (newPort is < 1 or > 65535)
            return Fail("端口必须在 1–65535。", 0, newPort, changes);

        int oldPort = ReadCurrentPort(runtimeRoot);
        bool oldListening = IsMysqldListening(oldPort);
        bool newFree = !IsPortListening(newPort);

        var iniResult = WriteMyIniPort(runtimeRoot, newPort);
        changes.AddRange(iniResult.Changes);

        var global = Path.Combine(runtimeRoot, "bin", "globalconfig");
        var areaLocal = Path.Combine(global, "area_config.local.lua");
        var dbconfig = Path.Combine(global, "dbconfig.lua");

        if (!File.Exists(areaLocal))
            changes.Add("跳过 area_config.local.lua（文件不存在）");
        else
        {
            var map = AreaLuaPortFields.ToDictionary(f => f, _ => newPort);
            changes.AddRange(PortConfig.WriteLuaInts(areaLocal, map));
        }

        if (!File.Exists(dbconfig))
            changes.Add("跳过 dbconfig.lua（文件不存在）");
        else
        {
            var map = DbConfigLuaPortFields.ToDictionary(f => f, _ => newPort);
            changes.AddRange(PortConfig.WriteLuaInts(dbconfig, map));
        }

        if (changes.Count == 0)
        {
            return new Result
            {
                Ok = true,
                Message = "各配置已是端口 " + newPort + "，无需改写。",
                Changes = changes,
                OldPort = oldPort,
                NewPort = newPort,
                OldPortStillListening = oldListening && oldPort != newPort,
                NewPortFree = newFree || oldPort == newPort,
            };
        }

        var msg = "已把 MySQL 端口改为 " + newPort + "（旧 " + oldPort + "）。\n- " + string.Join("\n- ", changes);
        if (oldListening && oldPort != newPort)
            msg += "\n注意：旧端口 " + oldPort + " 仍有 mysqld 在听——请先停旧库或「结束占用」，再用新端口启动。";
        if (!newFree && newPort != oldPort)
            msg += "\n注意：新端口 " + newPort + " 当前已被占用，启动前请换端口或清占用。";
        else if (newFree)
            msg += "\n新端口 " + newPort + " 当前空闲，可用「启动对应数据库」/「测试连接」。";

        return new Result
        {
            Ok = true,
            Message = msg,
            Changes = changes,
            OldPort = oldPort,
            NewPort = newPort,
            OldPortStillListening = oldListening && oldPort != newPort,
            NewPortFree = newFree || oldPort == newPort,
        };
    }

    static Result Fail(string message, int oldPort, int newPort, List<string> changes) => new()
    {
        Ok = false,
        Message = message,
        Changes = changes,
        OldPort = oldPort,
        NewPort = newPort,
    };

    static (bool Changed, List<string> Changes) WriteMyIniPort(string runtimeRoot, int port)
    {
        var changes = new List<string>();
        var iniPath = Path.Combine(runtimeRoot, "my.ini");
        if (!File.Exists(iniPath))
        {
            changes.Add("缺少 my.ini：" + iniPath);
            return (false, changes);
        }

        var lines = File.ReadAllLines(iniPath, Encoding.UTF8).ToList();
        bool changed = false;
        string portText = port.ToString();
        for (int i = 0; i < lines.Count; i++)
        {
            var t = lines[i].TrimStart();
            if (!t.StartsWith("port=", StringComparison.OrdinalIgnoreCase) &&
                !t.StartsWith("port =", StringComparison.OrdinalIgnoreCase))
                continue;
            var current = lines[i].Split('=', 2).Length > 1 ? lines[i].Split('=', 2)[1].Trim().Trim('"') : "";
            if (string.Equals(current, portText, StringComparison.Ordinal))
                return (false, changes);
            lines[i] = "port=" + portText;
            changes.Add("my.ini port: " + (string.IsNullOrEmpty(current) ? "（空）" : current) + " → " + portText);
            changed = true;
            break;
        }

        if (!changed)
        {
            int idx = lines.FindIndex(l => l.Trim().Equals("[mysqld]", StringComparison.OrdinalIgnoreCase));
            if (idx >= 0) lines.Insert(idx + 1, "port=" + portText);
            else lines.Insert(0, "port=" + portText);
            changes.Add("my.ini port: （缺省） → " + portText);
            changed = true;
        }

        if (changed)
        {
            var backup = iniPath + ".bak-port-" + DateTime.Now.ToString("yyyyMMdd-HHmmss");
            File.Copy(iniPath, backup, overwrite: false);
            File.WriteAllLines(iniPath, lines, new UTF8Encoding(encoderShouldEmitUTF8Identifier: false));
            changes.Add("my.ini 备份 " + Path.GetFileName(backup));
        }
        return (changed, changes);
    }
}

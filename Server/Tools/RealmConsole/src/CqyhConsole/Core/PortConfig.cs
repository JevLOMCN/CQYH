using System.Text.Json;
using System.Text.RegularExpressions;

namespace CqyhConsole.Core;

public sealed record PortEntry(string Label, int Port, string Source, string Field, string Owner)
{
    /// <summary>Gate takes the first free port counting up from this value, so the real port can be higher.</summary>
    public bool StartPort => Field.StartsWith("dwStart", StringComparison.Ordinal);
}

/// <summary>Reads listening ports from the runtime's lua and json configs. Read-only.</summary>
public static class PortConfig
{
    static readonly (string Label, string File, string Field, string Owner)[] LuaPorts =
    {
        ("Balance 对外（原生玩家入口）", "bsconfig.lua", "dwExternalPort", "balanceserver"),
        ("Balance 对内", "bsconfig.lua", "dwInternalPort", "balanceserver"),
        ("Gate 对外", "gtconfig.lua", "dwStartExternalPort", "gateserver"),
        ("Gate 对内", "gtconfig.lua", "dwStartInternalPort", "gateserver"),
        ("Login", "lsconfig.lua", "dwPort", "loginserver"),
        ("DBServer", "dbconfig.lua", "dwPort", "dbserver"),
        ("Manage ← Gate", "msconfig.lua", "dwGTPort", "manageserver"),
        ("Manage ← Game", "msconfig.lua", "dwGSPort", "manageserver"),
        ("Manage ← DB", "msconfig.lua", "dwDBPort", "manageserver"),
        ("Manage ← Login", "msconfig.lua", "dwLSPort", "manageserver"),
        ("Manage ← Balance", "msconfig.lua", "dwBSPort", "manageserver"),
        ("Manage ← DataLog", "msconfig.lua", "dwDLPort", "manageserver"),
        ("Manage ← GM", "msconfig.lua", "dwGMPort", "manageserver"),
        ("在线人数", "msconfig.lua", "dwOnlineRoleNumPort", "manageserver"),
        ("DataLog", "dlconfig.lua", "dwPort", "dlserver"),
        ("Guard", "commonconfig.lua", "dwGuardPort", "guardserver"),
        ("CertServer（全机共用）", "commonconfig.lua", "dwCSPort", "certserver"),
        ("NameServer（全机共用）", "nsconfig.lua", "dwPort", "nameserver"),
        ("MySQL", "area_config.local.lua", "dwDBPort", "mysql"),
    };

    public static List<PortEntry> Load(ConsoleSettings settings, RuntimeLayout? layout)
    {
        var list = new List<PortEntry>();
        foreach (var (label, file, field, owner) in LuaPorts)
        {
            var path = Path.Combine(settings.GlobalConfig, file);
            int? port = ReadLuaInt(path, field);
            if (port is int p)
                list.Add(new PortEntry(label, p, @"globalconfig\" + file, field, owner));
        }
        if (layout != null)
        {
            if (layout.WsPort > 0)
            {
                list.Add(new PortEntry("WS 玩家入口", layout.WsPort, "runtime-layout.json", "ws_endpoint", "gateserver"));
                list.Add(new PortEntry("WS 职业显示", layout.WsPort + 1, "runtime-layout.json", "ws_endpoint + 1", "account"));
            }
            if (layout.AccountMainPort > 0)
                list.Add(new PortEntry("账号服 客户端", layout.AccountMainPort, "runtime-layout.json", "account_main_port", "account"));
            if (layout.BackendPort > 0)
                list.Add(new PortEntry("账号服 票据校验", layout.BackendPort, "runtime-layout.json", "backend_port", "account"));
            if (layout.AliasPort > 0)
                list.Add(new PortEntry("账号服 别名", layout.AliasPort, "runtime-layout.json", "account_alias", "account"));
        }
        return list;
    }

    /// <summary>First top-level "field = number" assignment; ignores commented lines.</summary>
    public static int? ReadLuaInt(string path, string field)
    {
        if (!File.Exists(path)) return null;
        var pattern = new Regex(@"^\s*" + Regex.Escape(field) + @"\s*=\s*(\d+)");
        foreach (var line in File.ReadLines(path))
        {
            if (line.TrimStart().StartsWith("--", StringComparison.Ordinal)) continue;
            var m = pattern.Match(line);
            if (m.Success && int.TryParse(m.Groups[1].Value, out var v)) return v;
        }
        return null;
    }

    public static string? ReadLuaString(string path, string field)
    {
        if (!File.Exists(path)) return null;
        var pattern = new Regex(@"^\s*" + Regex.Escape(field) + @"\s*=\s*['""]([^'""]*)['""]");
        foreach (var line in File.ReadLines(path))
        {
            if (line.TrimStart().StartsWith("--", StringComparison.Ordinal)) continue;
            var m = pattern.Match(line);
            if (m.Success) return m.Groups[1].Value;
        }
        return null;
    }

    /// <summary>
    /// Rewrites the first non-comment assignment of <paramref name="field"/> = number.
    /// Preserves indentation and trailing comma/comments. Returns (changed, human note).
    /// </summary>
    public static (bool Changed, string? Note) WriteLuaInt(string path, string field, int value)
    {
        var notes = WriteLuaInts(path, new Dictionary<string, int> { [field] = value });
        if (notes.Count == 0) return (false, null);
        bool changed = notes.Any(n => n.Contains("→", StringComparison.Ordinal));
        return (changed, string.Join("；", notes));
    }

    /// <summary>Update several int fields in one lua file with a single backup.</summary>
    public static List<string> WriteLuaInts(string path, IReadOnlyDictionary<string, int> fields)
    {
        var notes = new List<string>();
        if (!File.Exists(path) || fields.Count == 0) return notes;
        var lines = File.ReadAllLines(path);
        var pending = new HashSet<string>(fields.Keys, StringComparer.Ordinal);
        bool changed = false;
        for (int i = 0; i < lines.Length && pending.Count > 0; i++)
        {
            if (lines[i].TrimStart().StartsWith("--", StringComparison.Ordinal)) continue;
            foreach (var field in pending.ToList())
            {
                var pattern = new Regex(@"^(\s*)" + Regex.Escape(field) + @"(\s*=\s*)(\d+)(.*)$");
                var m = pattern.Match(lines[i]);
                if (!m.Success) continue;
                var value = fields[field];
                var old = m.Groups[3].Value;
                pending.Remove(field);
                if (old == value.ToString()) break;
                lines[i] = m.Groups[1].Value + field + m.Groups[2].Value + value + m.Groups[4].Value;
                notes.Add(Path.GetFileName(path) + " " + field + ": " + old + " → " + value);
                changed = true;
                break;
            }
        }
        foreach (var missing in pending)
            notes.Add(Path.GetFileName(path) + " 未找到字段 " + missing);
        if (!changed) return notes.Where(n => n.Contains("未找到", StringComparison.Ordinal)).ToList();
        var backup = path + ".bak-port-" + DateTime.Now.ToString("yyyyMMdd-HHmmss");
        File.Copy(path, backup, overwrite: false);
        File.WriteAllLines(path, lines, new System.Text.UTF8Encoding(encoderShouldEmitUTF8Identifier: false));
        notes.Add(Path.GetFileName(path) + " 备份 " + Path.GetFileName(backup));
        return notes;
    }
}

public sealed class RuntimeLayout
{
    public string AccountExe { get; init; } = "";
    public string WsEndpoint { get; init; } = "";
    public int WsPort { get; init; }
    public int AccountMainPort { get; init; }
    public int BackendPort { get; init; }
    public int AliasPort { get; init; }
    public string NativeEndpoint { get; init; } = "";

    public static RuntimeLayout? Load(ConsoleSettings settings)
    {
        var path = Path.Combine(settings.RuntimeRoot, "runtime-layout.json");
        if (!File.Exists(path)) return null;
        using var doc = JsonDocument.Parse(File.ReadAllText(path));
        var r = doc.RootElement;
        string S(string n) => r.TryGetProperty(n, out var v) && v.ValueKind == JsonValueKind.String ? v.GetString()! : "";
        int I(string n) => r.TryGetProperty(n, out var v) && v.TryGetInt32(out var x) ? x : 0;
        int PortOf(string endpoint) => int.TryParse(endpoint.Split(':').LastOrDefault(), out var p) ? p : 0;
        var ws = S("ws_endpoint");
        return new RuntimeLayout
        {
            AccountExe = S("account_exe"),
            WsEndpoint = ws,
            WsPort = PortOf(ws),
            AccountMainPort = I("account_main_port"),
            BackendPort = I("backend_port"),
            AliasPort = PortOf(S("account_alias")),
            NativeEndpoint = S("native_endpoint_preserved"),
        };
    }
}

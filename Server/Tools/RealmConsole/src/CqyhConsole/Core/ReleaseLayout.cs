using System.Security.Cryptography;
using System.Text.Json;

namespace CqyhConsole.Core;

public sealed record LayoutCheck(string Path, bool Ok, string Detail, bool Required = true);

public sealed class ReleaseValidation
{
    public string ReleaseRoot { get; init; } = "";
    public string RuntimeRoot { get; init; } = "";
    public string? VersionHint { get; init; }
    public bool Ok => Items.Where(i => i.Required).All(i => i.Ok);
    public List<LayoutCheck> Items { get; } = new();
}

/// <summary>Read-only checks that a release package / runtime matches the accepted WS layout.</summary>
public static class ReleaseLayout
{
    static readonly (string Rel, string Label)[] RuntimeFiles =
    {
        ("ws_runtime.py", "生命周期脚本"),
        ("control.py", "控制器"),
        ("runtime-layout.json", "运行布局"),
        ("launcher.json", "窗口/商业开关"),
        ("my.ini", "MySQL 配置"),
        ("启动WS服务端.cmd", "启动入口"),
        ("关闭WS服务端.cmd", "关闭入口"),
        ("查看WS服务端状态.cmd", "状态入口"),
        ("account/WsAccountServer.exe", "账号服"),
        ("bin/global_config.lua", "全局配置入口"),
        ("bin/globalconfig/commonconfig.lua", "区服 commonconfig"),
        ("bin/globalconfig/area_config.local.lua", "本机覆盖"),
        ("bin/commonconfig/setting/drop_npc_id.txt", "爆率表"),
        ("bin/commonconfig/setting/drop_group.txt", "掉落组"),
        ("bin/commonconfig/setting/npc.txt", "NPC 模板"),
        ("bin/commonconfig/setting/real_money_shop.txt", "GMM 商城"),
        ("bin/_GUARD/guardserver64_d.exe", "Guard（预编译）"),
        ("bin/certserver/certserver64_d.exe", "CertServer（预编译）"),
    };

    static readonly (string Key, string RelDir)[] CoreServices =
    {
        ("gameserver", "bin/gameserver"),
        ("gateserver", "bin/gateserver"),
        ("manageserver", "bin/manageserver"),
        ("dbserver", "bin/dbserver"),
        ("balanceserver", "bin/balanceserver"),
        ("loginserver", "bin/loginserver"),
        ("nameserver", "bin/nameserver"),
    };

    public static ReleaseValidation ValidateReleaseRoot(string releaseRoot)
    {
        var root = ConsoleSettings.Normalize(releaseRoot);
        var result = new ReleaseValidation
        {
            ReleaseRoot = root,
            RuntimeRoot = Path.Combine(root, "runtime"),
            VersionHint = Path.GetFileName(root),
        };

        Add(result, Path.Combine(root, "RELEASE_NOTES.zh-CN.md"), "发布说明", required: false);
        Add(result, Path.Combine(root, "package-manifest.private.json"), "私有清单", required: true);
        Add(result, Path.Combine(root, "account", "WsAccountServer.exe"), "根账号 publish（可选暂存）", required: false);
        Add(result, Path.Combine(root, "runtime"), "候选 runtime 目录", required: true, isDir: true);

        if (Directory.Exists(result.RuntimeRoot))
            ValidateRuntime(result.RuntimeRoot, result);

        // Reparse points must not remain in a finished package.
        if (Directory.Exists(result.RuntimeRoot))
        {
            try
            {
                var links = Directory.EnumerateFileSystemEntries(result.RuntimeRoot, "*", SearchOption.AllDirectories)
                    .Where(IsReparsePoint)
                    .Take(8)
                    .ToList();
                result.Items.Add(new LayoutCheck(
                    result.RuntimeRoot + " (reparse)",
                    links.Count == 0,
                    links.Count == 0 ? "无残留重解析点" : "仍有重解析点：" + string.Join("；", links.Select(Rel)),
                    Required: true));
            }
            catch (Exception ex)
            {
                result.Items.Add(new LayoutCheck(result.RuntimeRoot + " (reparse)", false, "扫描失败：" + ex.Message));
            }
        }

        return result;
    }

    public static ReleaseValidation ValidateRuntime(string runtimeRoot, ReleaseValidation? into = null)
    {
        var root = ConsoleSettings.Normalize(runtimeRoot);
        var result = into ?? new ReleaseValidation { RuntimeRoot = root, ReleaseRoot = Directory.GetParent(root)?.FullName ?? "" };
        result = new ReleaseValidation
        {
            ReleaseRoot = result.ReleaseRoot,
            RuntimeRoot = root,
            VersionHint = result.VersionHint,
        };
        if (into != null)
        {
            // mutate shared list when validating as part of package
            foreach (var f in RuntimeFiles)
                Add(into, Path.Combine(root, f.Rel.Replace('/', Path.DirectorySeparatorChar)), f.Label, required: true);
            ValidateGuardChain(root, into);
            foreach (var (key, rel) in CoreServices)
            {
                var dir = Path.Combine(root, rel.Replace('/', Path.DirectorySeparatorChar));
                var probe = new ConsoleSettings { RuntimeRoot = root };
                var exe = ServiceBinaries.ResolveExe(probe, key);
                var ok = exe != null && File.Exists(exe);
                into.Items.Add(new LayoutCheck(exe ?? dir, ok, ok ? Path.GetFileName(exe!) : "缺少核心程序", Required: true));
            }
            return into;
        }

        foreach (var f in RuntimeFiles)
            Add(result, Path.Combine(root, f.Rel.Replace('/', Path.DirectorySeparatorChar)), f.Label, required: true);
        ValidateGuardChain(root, result);
        foreach (var (key, rel) in CoreServices)
        {
            var dir = Path.Combine(root, rel.Replace('/', Path.DirectorySeparatorChar));
            var probe = new ConsoleSettings { RuntimeRoot = root };
            var exe = ServiceBinaries.ResolveExe(probe, key);
            var ok = exe != null && File.Exists(exe);
            result.Items.Add(new LayoutCheck(exe ?? dir, ok, ok ? Path.GetFileName(exe!) : "缺少核心程序", Required: true));
        }
        return result;
    }

    public static string? ReadManifestHint(string releaseRoot)
    {
        var path = Path.Combine(ConsoleSettings.Normalize(releaseRoot), "package-manifest.private.json");
        if (!File.Exists(path)) return null;
        try
        {
            using var doc = JsonDocument.Parse(File.ReadAllText(path));
            var r = doc.RootElement;
            var cfg = r.TryGetProperty("configuration", out var c) ? c.GetString() : null;
            var services = r.TryGetProperty("services", out var s) && s.ValueKind == JsonValueKind.Array
                ? string.Join(",", s.EnumerateArray().Select(x => x.GetString()).Where(x => x != null))
                : "";
            return (cfg ?? "?") + " · services=" + services;
        }
        catch { return null; }
    }

    public static string Sha256(string path)
    {
        using var stream = File.OpenRead(path);
        return Convert.ToHexString(SHA256.HashData(stream)).ToLowerInvariant();
    }

    const int GuardControlPort = 8810;

    static void ValidateGuardChain(string runtimeRoot, ReleaseValidation result)
    {
        var common = Path.Combine(runtimeRoot, "bin", "globalconfig", "commonconfig.lua");
        var luaPort = PortConfig.ReadLuaInt(common, "dwGuardPort");
        var portOk = luaPort == GuardControlPort;
        result.Items.Add(new LayoutCheck(
            common + " · dwGuardPort",
            portOk,
            portOk
                ? $"Guard 控制端口 {GuardControlPort}（与 control.py / ShareMem GD 一致）"
                : $"commonconfig dwGuardPort={luaPort?.ToString() ?? "缺失"}，应为 {GuardControlPort}；改端口须同步 control.py 与云服",
            Required: true));

        var cred = Path.Combine(runtimeRoot, "credentials.json");
        var credOk = File.Exists(cred);
        result.Items.Add(new LayoutCheck(
            cred,
            credOk,
            credOk
                ? "Guard 凭据 credentials.json（python guard / guard-status 连 8810）"
                : "缺少 credentials.json — Manage 连 GD 与控制台停服均需 Guard 8810",
            Required: true));

        var binLog = Path.Combine(runtimeRoot, "bin", "log");
        var logWritable = false;
        if (Directory.Exists(binLog))
        {
            try
            {
                var probe = Path.Combine(binLog, ".write-probe-" + Guid.NewGuid().ToString("N"));
                File.WriteAllText(probe, "");
                File.Delete(probe);
                logWritable = true;
            }
            catch { /* ignore */ }
        }
        result.Items.Add(new LayoutCheck(
            binLog,
            logWritable,
            logWritable
                ? "bin\\log 可写（Guard 日志清理 / 各服 g_ReportLog）"
                : "bin\\log 不可写或不存在 — 启服前 control.py 会 ensure_runtime_bin_log，但部署时应去掉只读",
            Required: false));
    }

    static void Add(ReleaseValidation result, string path, string label, bool required, bool isDir = false)
    {
        bool ok = isDir ? Directory.Exists(path) : File.Exists(path);
        string detail = ok
            ? (isDir ? "目录存在" : PrettySize(path))
            : (required ? "缺失" : "可选，未找到");
        result.Items.Add(new LayoutCheck(path, ok || !required, label + " · " + detail, required));
    }

    static string PrettySize(string path)
    {
        try
        {
            var len = new FileInfo(path).Length;
            return len >= 1024 * 1024 ? $"{len / (1024d * 1024):0.0} MB" : $"{len} B";
        }
        catch { return "存在"; }
    }

    static bool IsReparsePoint(string path)
    {
        try { return (File.GetAttributes(path) & FileAttributes.ReparsePoint) != 0; }
        catch { return false; }
    }

    static string Rel(string path)
    {
        try { return Path.GetFileName(path); }
        catch { return path; }
    }
}

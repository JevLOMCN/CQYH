namespace CqyhConsole.Core;

/// <summary>
/// Resolves on-disk EXE names for the current runtime layout.
/// Release packages use *64.exe for rebuilt cores; cert/Guard stay on prebuilt *_d.exe.
/// Debug live instances keep *_d.exe for the rebuilt cores as well.
/// </summary>
public static class ServiceBinaries
{
    static readonly Dictionary<string, string[]> Candidates = new(StringComparer.OrdinalIgnoreCase)
    {
        ["gameserver"] = ["gameserver64.exe", "gameserver64_d.exe"],
        ["gateserver"] = ["gateserver64.exe", "gateserver64_d.exe"],
        ["manageserver"] = ["manageserver64.exe", "manageserver64_d.exe"],
        ["dbserver"] = ["dbserver64.exe", "dbserver64_d.exe"],
        ["balanceserver"] = ["balanceserver64.exe", "balanceserver64_d.exe"],
        ["loginserver"] = ["loginserver64.exe", "loginserver64_d.exe"],
        ["nameserver"] = ["nameserver64.exe", "nameserver64_d.exe"],
        ["certserver"] = ["certserver64_d.exe", "certserver64.exe"],
        ["guardserver"] = ["guardserver64_d.exe", "guardserver64.exe"],
    };

    public static string? DirectoryFor(ConsoleSettings settings, string key) => key switch
    {
        "guardserver" => Path.Combine(settings.Bin, "_GUARD"),
        "account" => Path.Combine(settings.RuntimeRoot, "account"),
        "mysql" => null,
        _ => Path.Combine(settings.Bin, key),
    };

    public static string? ResolveExe(ConsoleSettings settings, string key)
    {
        if (key == "account")
        {
            var layout = RuntimeLayout.Load(settings);
            if (!string.IsNullOrWhiteSpace(layout?.AccountExe) && File.Exists(layout.AccountExe))
                return layout.AccountExe;
            var fallback = Path.Combine(settings.RuntimeRoot, "account", "WsAccountServer.exe");
            return File.Exists(fallback) ? fallback : fallback;
        }

        if (key == "mysql") return null;
        if (!Candidates.TryGetValue(key, out var names)) return null;
        var dir = DirectoryFor(settings, key);
        if (dir == null) return null;
        foreach (var name in names)
        {
            var path = Path.Combine(dir, name);
            if (File.Exists(path)) return path;
        }
        return Path.Combine(dir, names[0]);
    }

    public static string Label(ConsoleSettings settings, string key)
    {
        var path = ResolveExe(settings, key);
        return path == null ? key : Path.GetFileName(path);
    }

    public static bool IsReleaseNamed(ConsoleSettings settings)
    {
        var gs = ResolveExe(settings, "gameserver");
        return gs != null && gs.EndsWith("gameserver64.exe", StringComparison.OrdinalIgnoreCase)
               && !gs.EndsWith("gameserver64_d.exe", StringComparison.OrdinalIgnoreCase);
    }
}

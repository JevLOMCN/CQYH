using System.Text;
using System.Text.Json;

namespace CqyhConsole.Core;

public sealed class ConsoleSettings
{
    public string RuntimeRoot { get; set; } = "";
    public string ReleaseRoot { get; set; } = "";
    public string Python { get; set; } = "";
    public int RefreshSeconds { get; set; } = 3;

    /// <summary>Console-private MySQL overrides for test/query. Empty fields fall back to area_config/dbconfig.</summary>
    public string MysqlHost { get; set; } = "";
    public int MysqlPort { get; set; } = 0;
    public string MysqlUser { get; set; } = "";
    public string MysqlPassword { get; set; } = "";

    /// <summary>Runtimes the console must never deploy-overwrite. Auto-synced to RuntimeRoot.</summary>
    public List<string> ProtectedRuntimeRoots { get; set; } = new();

    public string Bin => Path.Combine(RuntimeRoot, "bin");
    public string GlobalConfig => Path.Combine(Bin, "globalconfig");
    public string CommonConfig => Path.Combine(Bin, "commonconfig");
    public string SettingDir => Path.Combine(CommonConfig, "setting");
    public string SceneDir => Path.Combine(CommonConfig, "scene");
    public string LogRoot => Path.Combine(Bin, "log");
    public string ReleaseRuntime => string.IsNullOrWhiteSpace(ReleaseRoot) ? "" : Path.Combine(ReleaseRoot, "runtime");
    public string ReleaseManifest => string.IsNullOrWhiteSpace(ReleaseRoot) ? "" : Path.Combine(ReleaseRoot, "package-manifest.private.json");
    public string ReleaseNotes => string.IsNullOrWhiteSpace(ReleaseRoot) ? "" : Path.Combine(ReleaseRoot, "RELEASE_NOTES.zh-CN.md");

    public static string FilePath => Path.Combine(AppContext.BaseDirectory, "console.json");

    public bool IsProtectedRuntime(string? root = null)
    {
        var target = Normalize(root ?? RuntimeRoot);
        return ProtectedRuntimeRoots.Any(p => string.Equals(Normalize(p), target, StringComparison.OrdinalIgnoreCase));
    }

    public static string Normalize(string path)
    {
        try { return Path.GetFullPath(Environment.ExpandEnvironmentVariables(path)).TrimEnd('\\', '/'); }
        catch { return path.TrimEnd('\\', '/'); }
    }

    /// <summary>Persist paths with forward slashes so hand-editing console.json needs no JSON escaping of backslashes.</summary>
    public static string JsonPath(string path) => Normalize(path).Replace('\\', '/');

    public static ConsoleSettings Load()
    {
        if (!File.Exists(FilePath))
            return new ConsoleSettings();
        using var doc = JsonDocument.Parse(File.ReadAllText(FilePath));
        var root = doc.RootElement;
        string Str(string name, string fallback = "") =>
            root.TryGetProperty(name, out var v) && v.ValueKind == JsonValueKind.String
                ? Environment.ExpandEnvironmentVariables(v.GetString()!) : fallback;
        int refresh = root.TryGetProperty("refreshSeconds", out var r) && r.TryGetInt32(out var n) ? n : 3;
        var settings = new ConsoleSettings
        {
            RuntimeRoot = Str("runtimeRoot"),
            ReleaseRoot = Str("releaseRoot"),
            Python = Str("python"),
            RefreshSeconds = Math.Clamp(refresh, 1, 60),
            MysqlHost = Str("mysqlHost"),
            MysqlUser = Str("mysqlUser"),
            MysqlPassword = Str("mysqlPassword"),
        };
        if (root.TryGetProperty("mysqlPort", out var mp) && mp.TryGetInt32(out var port))
            settings.MysqlPort = port;
        // Nested object form also accepted.
        if (root.TryGetProperty("mysql", out var mysql) && mysql.ValueKind == JsonValueKind.Object)
        {
            if (mysql.TryGetProperty("host", out var h) && h.ValueKind == JsonValueKind.String)
                settings.MysqlHost = Environment.ExpandEnvironmentVariables(h.GetString()!);
            if (mysql.TryGetProperty("port", out var p) && p.TryGetInt32(out var pn))
                settings.MysqlPort = pn;
            if (mysql.TryGetProperty("user", out var u) && u.ValueKind == JsonValueKind.String)
                settings.MysqlUser = u.GetString()!;
            if (mysql.TryGetProperty("password", out var pw) && pw.ValueKind == JsonValueKind.String)
                settings.MysqlPassword = pw.GetString()!;
        }
        if (root.TryGetProperty("protectedRuntimeRoots", out var arr) && arr.ValueKind == JsonValueKind.Array)
        {
            settings.ProtectedRuntimeRoots = arr.EnumerateArray()
                .Where(x => x.ValueKind == JsonValueKind.String)
                .Select(x => Environment.ExpandEnvironmentVariables(x.GetString()!))
                .Where(x => x.Length > 0)
                .ToList();
        }
        if (settings.RuntimeRoot.Length > 0 && settings.ProtectedRuntimeRoots.Count == 0)
            settings.SyncProtectedToRuntime();
        return settings;
    }

    public void SyncProtectedToRuntime()
    {
        if (string.IsNullOrWhiteSpace(RuntimeRoot)) return;
        ProtectedRuntimeRoots = new List<string> { Normalize(RuntimeRoot) };
    }

    public void ApplyRoots(string runtimeRoot, string releaseRoot, string python)
    {
        var runtime = Normalize(runtimeRoot);
        if (!Directory.Exists(runtime))
            throw new DirectoryNotFoundException("运行目录不存在：" + runtime);
        if (!File.Exists(Path.Combine(runtime, "ws_runtime.py")))
            throw new InvalidOperationException("该目录不是 WS 运行根（缺少 ws_runtime.py）：" + runtime);

        var release = string.IsNullOrWhiteSpace(releaseRoot) ? "" : Normalize(releaseRoot);
        if (release.Length > 0 && !Directory.Exists(release))
            throw new DirectoryNotFoundException("release 目录不存在：" + release);

        if (!PythonFinder.IsUsable(python))
            throw new InvalidOperationException("Python 路径无效：" + python);

        RuntimeRoot = runtime;
        ReleaseRoot = release;
        Python = Normalize(python);
        SyncProtectedToRuntime();
        Save();
        // Zone packages are often copied from another drive; rewrite my.ini absolute paths now
        // so start-db does not keep launching against the old D:\1.05\... layout.
        MysqlIniFix.EnsureLocalPaths(RuntimeRoot);
    }

    public void SetMysqlOverride(string host, int port, string user, string password)
    {
        MysqlHost = host.Trim();
        MysqlPort = port;
        MysqlUser = user.Trim();
        MysqlPassword = password;
        Save();
    }

    public void Save()
    {
        var json = JsonSerializer.Serialize(new Dictionary<string, object?>
        {
            ["runtimeRoot"] = string.IsNullOrWhiteSpace(RuntimeRoot) ? "" : JsonPath(RuntimeRoot),
            ["releaseRoot"] = string.IsNullOrWhiteSpace(ReleaseRoot) ? "" : JsonPath(ReleaseRoot),
            ["python"] = string.IsNullOrWhiteSpace(Python) ? "" : JsonPath(Python),
            ["refreshSeconds"] = RefreshSeconds,
            ["protectedRuntimeRoots"] = ProtectedRuntimeRoots.Select(JsonPath).ToList(),
            ["mysql"] = new Dictionary<string, object?>
            {
                ["host"] = MysqlHost,
                ["port"] = MysqlPort,
                ["user"] = MysqlUser,
                ["password"] = MysqlPassword,
            },
        }, new JsonSerializerOptions { WriteIndented = true });
        File.WriteAllText(FilePath, json + Environment.NewLine, new UTF8Encoding(false));
    }

    public void PointRuntime(string runtimeRoot)
    {
        ApplyRoots(runtimeRoot, ReleaseRoot, Python);
    }
}

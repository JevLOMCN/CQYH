using System.Reflection;
using System.Text.Json;
using Wushuang.Launcher.Core;

namespace Wushuang.Launcher;

public static class ReleaseConfiguration
{
    private static readonly JsonSerializerOptions JsonOptions = new()
    {
        PropertyNameCaseInsensitive = true,
        ReadCommentHandling = JsonCommentHandling.Skip,
        AllowTrailingCommas = true
    };
    private static readonly IReadOnlyDictionary<string, string> Metadata =
        typeof(ReleaseConfiguration).Assembly
            .GetCustomAttributes<AssemblyMetadataAttribute>()
            .ToDictionary(static a => a.Key, static a => a.Value ?? "", StringComparer.Ordinal);

    public static string LauncherName => Metadata["Launcher.Name"];
    public static string ListUrl => Metadata["Launcher.ListUrl"];
    public static bool RequiresSwvenCpp => Metadata.GetValueOrDefault("Launcher.ClientAdapter", "") == "SwvenCpp";
    public static string AccountServer => Metadata["Launcher.AccountServer"];
    public static string ListKey => Metadata.GetValueOrDefault("Launcher.ListKey", "");
    public static string ClientKey => Metadata.GetValueOrDefault("Launcher.ClientKey", "");
    public static string DocumentsGameFolder =>
        Metadata.GetValueOrDefault("Launcher.DocumentsGameFolder", LauncherSettings.DefaultDocumentsGameFolder);

    public static LauncherSettings LoadSettings(string path)
    {
        var settings = LauncherSettings.Load(path);
        settings.OverrideBuiltInEndpoints = false;
        settings.ListUrl = ListUrl;
        settings.AccountServer = AccountServer;
        // swven：Auto 会在 launcher.ini + CQYHHook 存在时走 SwvenHook（zcode 链路）
        settings.LaunchMode = "Auto";
        settings.ListKey = ListKey;
        settings.DocumentsGameFolder = DocumentsGameFolder;

        var launcherDir = ClientRootDirectory.FromExecutable(Environment.ProcessPath, AppContext.BaseDirectory);
        MergeLauncherJsonFromInstallDir(settings, launcherDir);
        settings.ListUrl = ListUrl;
        settings.AccountServer = AccountServer;
        // The executable's own directory is authoritative, including shortcut launches.
        // Never use saved ClientRoot, process CWD, parent/sibling discovery or JSON paths.
        settings.ClientRoot = Path.GetFullPath(launcherDir);
        settings.Validate();
        return settings;
    }

    static void MergeLauncherJsonFromInstallDir(LauncherSettings settings, string launcherDir)
    {
        var jsonPath = Path.Combine(launcherDir, RequiresSwvenCpp ? "swven-cpp.launcher.json" : "launcher.json");
        if (!File.Exists(jsonPath))
            return;

        try
        {
            var json = JsonSerializer.Deserialize<LauncherSettings>(File.ReadAllText(jsonPath), JsonOptions);
            if (json is null)
                return;

            if (json.OverrideBuiltInEndpoints)
            {
                if (!string.IsNullOrWhiteSpace(json.ListUrl))
                    settings.ListUrl = json.ListUrl.Trim();
                if (!string.IsNullOrWhiteSpace(json.AccountServer))
                    settings.AccountServer = json.AccountServer.Trim();
            }

            if (!string.IsNullOrWhiteSpace(json.LaunchMode))
                settings.LaunchMode = json.LaunchMode.Trim();
            if (json.NetworkTimeoutSeconds is >= 1 and <= 300)
                settings.NetworkTimeoutSeconds = json.NetworkTimeoutSeconds;
            if (!string.IsNullOrWhiteSpace(json.DocumentsGameFolder))
                settings.DocumentsGameFolder = json.DocumentsGameFolder.Trim();
            settings.AllowSwvenCefFallback = json.AllowSwvenCefFallback;
        }
        catch
        {
            /* 使用编译期默认 + preferences */
        }
    }
}

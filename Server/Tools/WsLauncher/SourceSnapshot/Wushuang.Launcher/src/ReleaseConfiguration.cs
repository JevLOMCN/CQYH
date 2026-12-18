using System.Reflection;
using Wushuang.Launcher.Core;

namespace Wushuang.Launcher;

public static class ReleaseConfiguration
{
    private static readonly IReadOnlyDictionary<string, string> Metadata =
        typeof(ReleaseConfiguration).Assembly
            .GetCustomAttributes<AssemblyMetadataAttribute>()
            .ToDictionary(static a => a.Key, static a => a.Value ?? "", StringComparer.Ordinal);

    public static string LauncherName => Metadata["Launcher.Name"];
    public static string ListUrl => Metadata["Launcher.ListUrl"];
    public static string AccountServer => Metadata["Launcher.AccountServer"];
    public static string ListKey => Metadata.GetValueOrDefault("Launcher.ListKey", "");
    public static string ClientKey => Metadata.GetValueOrDefault("Launcher.ClientKey", "");
    public static string DocumentsGameFolder =>
        Metadata.GetValueOrDefault("Launcher.DocumentsGameFolder", LauncherSettings.DefaultDocumentsGameFolder);

    public static LauncherSettings LoadSettings(string path, string installationDirectory, string? legacyPath = null)
    {
        var settings = LauncherPreferenceStore.Load(path, legacyPath);
        settings.ListUrl = ListUrl;
        settings.AccountServer = AccountServer;
        settings.ListKey = ListKey;
        settings.DocumentsGameFolder = DocumentsGameFolder;
        settings.ClientRoot = LauncherSettings.ResolveInstalledClientRoot(settings.ClientRoot,
            installationDirectory);
        settings.Validate();
        return settings;
    }
}

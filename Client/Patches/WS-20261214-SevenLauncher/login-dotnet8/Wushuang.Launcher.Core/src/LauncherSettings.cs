using System.Text;
using System.Text.Json;
using System.Text.Json.Serialization;

namespace Wushuang.Launcher.Core;

public sealed class LauncherSettings
{
    public const string GameRelativePathWin64 = "Binaries/Win64/MMOGame-Win64-Shipping.exe";
    public const string GameRelativePathWin32 = "Binaries/Win32/MMOGame-Win32-Shipping.exe";
    public const string GameRelativePathWin64Alt = "Binaries/Win64/MMOGame.exe";
    /// <summary>兼容旧字段；实际以 ResolveGameRelativePath 为准。</summary>
    public const string GameRelativePath = GameRelativePathWin32;
    public const string DefaultDocumentsGameFolder = "JJMir3D";

    public string ListUrl { get; set; } = "http://127.0.0.1:8083/http/list.txt";
    public string AccountServer { get; set; } = "127.0.0.1:8011";

    [JsonIgnore]
    public string ListKey { get; set; } = "";

    /// <summary>文档\My Games\{DocumentsGameFolder}\MMOGame\Config</summary>
    [JsonIgnore]
    public string DocumentsGameFolder { get; set; } = DefaultDocumentsGameFolder;

    public string ClientRoot { get; set; } = "";
    public string PromotionUuid { get; set; } = "";
    /// <summary>Auto / Sdot / Sdo / WeGame。当前真端 Shipping 用 Sdot。</summary>
    public string LaunchMode { get; set; } = "Auto";
    public int NetworkTimeoutSeconds { get; set; } = 15;
    /// <summary>为 true 时，launcher.json 中的 ListUrl/AccountServer 覆盖编译期默认值。</summary>
    public bool OverrideBuiltInEndpoints { get; set; }

    /// <summary>SwvenHook 失败时是否回退打开客户端 CEF Launcher.exe（默认否）。</summary>
    public bool AllowSwvenCefFallback { get; set; }

    public static LauncherSettings Load(string file)
    {
        if (!OperatingSystem.IsWindows()) throw new PlatformNotSupportedException();
        if (!File.Exists(file)) return new LauncherSettings();
        try {
            var plain = System.Security.Cryptography.ProtectedData.Unprotect(File.ReadAllBytes(file), null,
                System.Security.Cryptography.DataProtectionScope.CurrentUser);
            return new LauncherSettings { ClientRoot = Encoding.UTF8.GetString(plain) };
        } catch (System.Security.Cryptography.CryptographicException) { return new LauncherSettings(); }
    }

    public void Save(string file)
    {
        if (!OperatingSystem.IsWindows()) throw new PlatformNotSupportedException();
        Directory.CreateDirectory(Path.GetDirectoryName(Path.GetFullPath(file))!);
        var data = System.Security.Cryptography.ProtectedData.Protect(Encoding.UTF8.GetBytes(ClientRoot), null,
            System.Security.Cryptography.DataProtectionScope.CurrentUser);
        var temp = file + ".tmp";
        File.WriteAllBytes(temp, data);
        File.Move(temp, file, true);
    }

    public static IEnumerable<string> GameRelativeCandidates()
    {
        // Prefer the newly compiled x64 client when multiple architectures coexist.
        yield return GameRelativePathWin64Alt;
        yield return GameRelativePathWin64;
        yield return GameRelativePathWin32;
    }

    public static string? ResolveGameRelativePath(string clientRoot)
    {
        foreach (var rel in GameRelativeCandidates())
        {
            if (File.Exists(Path.Combine(clientRoot, rel)))
                return rel.Replace('\\', '/');
        }

        return null;
    }

    public static string RequireGameRelativePath(string clientRoot) =>
        ResolveGameRelativePath(clientRoot)
        ?? throw new FileNotFoundException(
            "找不到游戏程序。请选择包含 Binaries\\Win32\\MMOGame-Win32-Shipping.exe 或 Win64 程序的客户端目录。",
            Path.Combine(clientRoot, GameRelativePathWin32));

    public static bool IsWin32Client(string clientRoot)
    {
        var rel = ResolveGameRelativePath(clientRoot);
        return rel is not null && rel.Contains("Win32", StringComparison.OrdinalIgnoreCase);
    }

    public static bool IsSourceReleaseClient(string clientRoot)
    {
        var rel = ResolveGameRelativePath(clientRoot);
        if (rel is null || !string.Equals(rel, GameRelativePathWin64Alt, StringComparison.OrdinalIgnoreCase))
            return false;
        var version = System.Diagnostics.FileVersionInfo.GetVersionInfo(Path.Combine(clientRoot, rel));
        return version.FileVersion == "0.0.0.0" && version.FileMajorPart == 1 && version.FileMinorPart == 0
            && version.FileBuildPart == 0 && version.FilePrivatePart == 0;
    }

    public static string FindClientRoot(string start)
    {
        // 优先：登录器所在目录 / 当前工作目录（及其上级、同级 CQYH）
        var seeds = new List<string>();
        void AddSeed(string? path)
        {
            if (string.IsNullOrWhiteSpace(path)) return;
            try { seeds.Add(Path.GetFullPath(path)); } catch { /* ignore */ }
        }

        AddSeed(start);
        AddSeed(Path.GetDirectoryName(Environment.ProcessPath));
        AddSeed(AppContext.BaseDirectory);
        try { AddSeed(Directory.GetCurrentDirectory()); } catch { /* ignore */ }

        foreach (var seed in seeds.Distinct(StringComparer.OrdinalIgnoreCase))
        {
            for (var dir = new DirectoryInfo(seed); dir is not null; dir = dir.Parent)
            {
                foreach (var candidate in new[]
                         {
                             dir.FullName,
                             Path.Combine(dir.FullName, "CQYH"),
                             Path.Combine(dir.FullName, "CQYH_无双")
                         })
                {
                    if (ResolveGameRelativePath(candidate) is not null)
                        return candidate;
                }
            }
        }

        // 兜底：常见本机路径（仅当登录器旁没有客户端时；优先新稳定版）
        foreach (var known in new[]
                 {
                     @"C:\CQYH\swvenClassis",
                     @"D:\Client 1.0.0.2 115948\CQYH",
                     @"D:\Client 1.0.0.2 104129\CQYH",
                     @"D:\Client\CQYH",
                     Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Desktop), "CQYH")
                 })
        {
            if (ResolveGameRelativePath(known) is not null)
                return known;
        }

        return "";
    }

    public void Validate()
    {
        ValidateListUrl(ListUrl);
        ServerEndpoint.Parse(AccountServer);
        if (NetworkTimeoutSeconds is < 1 or > 300)
            throw new InvalidDataException("网络超时应为 1–300 秒。");
        if (LaunchMode is not ("Auto" or "WeGame" or "Sdo" or "Sdot" or "SwvenHook"))
            throw new InvalidDataException("LaunchMode 支持 Auto、Sdot、Sdo、WeGame、SwvenHook。");
        if (PromotionUuid.IndexOfAny(['/', '\r', '\n', '\0']) >= 0)
            throw new InvalidDataException("PromotionUuid 含非法字符。");
        DocumentsGameFolder = DocumentsGameFolder.Trim();
        ValidateDocumentsGameFolder(DocumentsGameFolder);
    }

    public static void ValidateListUrl(string listUrl)
    {
        if (TryResolveLocalListPath(listUrl, out _))
            return;

        if (!Uri.TryCreate(listUrl, UriKind.Absolute, out var uri) || uri.Scheme is not ("http" or "https" or "file"))
            throw new InvalidDataException("列表地址必须为 HTTP/HTTPS、file:// 或本地 list.txt 路径。");
    }

    public static bool TryResolveLocalListPath(string listUrl, out string fullPath)
    {
        fullPath = "";
        if (string.IsNullOrWhiteSpace(listUrl))
            return false;

        var trimmed = listUrl.Trim();
        if (Uri.TryCreate(trimmed, UriKind.Absolute, out var uri) && uri.Scheme == "file")
        {
            fullPath = uri.LocalPath;
            return File.Exists(fullPath);
        }

        if (trimmed.EndsWith(".txt", StringComparison.OrdinalIgnoreCase)
            || trimmed.Contains('\\')
            || trimmed.StartsWith("./", StringComparison.Ordinal)
            || trimmed.StartsWith(".\\", StringComparison.Ordinal))
        {
            fullPath = Path.IsPathRooted(trimmed)
                ? trimmed
                : Path.GetFullPath(Path.Combine(
                    Path.GetDirectoryName(Environment.ProcessPath) ?? AppContext.BaseDirectory,
                    trimmed));
            return File.Exists(fullPath);
        }

        return false;
    }

    public static void ValidateDocumentsGameFolder(string name)
    {
        if (string.IsNullOrWhiteSpace(name))
            throw new InvalidDataException("DocumentsGameFolder 不能为空。");
        name = name.Trim();
        if (name.IndexOfAny(Path.GetInvalidFileNameChars()) >= 0
            || name.Contains('/') || name.Contains('\\')
            || name is "." or "..")
            throw new InvalidDataException("DocumentsGameFolder 必须是单层目录名。");
        if (name.Length > 64)
            throw new InvalidDataException("DocumentsGameFolder 过长。");
    }
}

using System.Text;
using System.Text.Json;
using System.Text.Json.Serialization;

namespace Wushuang.Launcher.Core;

public sealed class LauncherSettings
{
    public const string GameRelativePath = "Binaries/Win64/MMOGame-Win64-Shipping.exe";
    public const string DefaultDocumentsGameFolder = "JJMIR";

    public string ListUrl { get; set; } = "http://127.0.0.1:8080/http/list.txt";
    public string AccountServer { get; set; } = "127.0.0.1:8001";

    [JsonIgnore]
    public string ListKey { get; set; } = "";

    /// <summary>文档\My Games\{DocumentsGameFolder}\MMOGame\Config</summary>
    [JsonIgnore]
    public string DocumentsGameFolder { get; set; } = DefaultDocumentsGameFolder;

    public string ClientRoot { get; set; } = "";
    public string PromotionUuid { get; set; } = "";
    public string LaunchMode { get; set; } = "Auto";
    public int NetworkTimeoutSeconds { get; set; } = 15;

    public static LauncherSettings Load(string file)
    {
        if (!File.Exists(file))
            return new LauncherSettings();

        return JsonSerializer.Deserialize<LauncherSettings>(File.ReadAllText(file), new JsonSerializerOptions
        {
            PropertyNameCaseInsensitive = true
        }) ?? throw new InvalidDataException("launcher.json 内容为空。");
    }

    public void Save(string file)
    {
        var dto = new
        {
            ClientRoot,
            PromotionUuid,
            LaunchMode,
            NetworkTimeoutSeconds
        };
        File.WriteAllText(file, JsonSerializer.Serialize(dto, new JsonSerializerOptions { WriteIndented = true }),
            new UTF8Encoding(false));
    }

    public static string FindClientRoot(string start)
    {
        for (var dir = new DirectoryInfo(start); dir is not null; dir = dir.Parent)
        {
            foreach (var candidate in new[] { dir.FullName, Path.Combine(dir.FullName, "CQYH_无双") })
            {
                if (File.Exists(Path.Combine(candidate, GameRelativePath)))
                    return candidate;
            }
        }

        return "";
    }

    public void ApplyServerList(ServerListResult list)
    {
        if (!string.IsNullOrWhiteSpace(list.AccountServer))
            AccountServer = ServerEndpoint.Parse(list.AccountServer).ToString();
    }

    public static string ResolveInstalledClientRoot(string savedRoot, string launcherDirectory)
    {
        var adjacent = FindClientRoot(launcherDirectory);
        if (adjacent.Length > 0) return adjacent;
        if (!string.IsNullOrWhiteSpace(savedRoot) && File.Exists(Path.Combine(savedRoot, GameRelativePath)))
            return Path.GetFullPath(savedRoot);
        return "";
    }

    public void Validate()
    {
        if (!Uri.TryCreate(ListUrl, UriKind.Absolute, out var uri) || uri.Scheme is not ("http" or "https"))
            throw new InvalidDataException("列表地址必须为 HTTP 或 HTTPS 地址。");
        ServerEndpoint.Parse(AccountServer);
        if (NetworkTimeoutSeconds is < 1 or > 300)
            throw new InvalidDataException("网络超时应为 1–300 秒。");
        if (LaunchMode is not ("Auto" or "WeGame" or "Sdo"))
            throw new InvalidDataException("LaunchMode 支持 Auto、WeGame、Sdo。");
        if (PromotionUuid.IndexOfAny(['/', '\r', '\n', '\0']) >= 0)
            throw new InvalidDataException("PromotionUuid 含非法字符。");
        DocumentsGameFolder = DocumentsGameFolder.Trim();
        ValidateDocumentsGameFolder(DocumentsGameFolder);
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

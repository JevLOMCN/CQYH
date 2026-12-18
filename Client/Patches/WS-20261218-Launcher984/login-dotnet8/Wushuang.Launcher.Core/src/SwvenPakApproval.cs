using System.Security.Cryptography;
using System.Text.Json;

namespace Wushuang.Launcher.Core;

/// <summary>Exact local update receipt plus the scene data required by the compiled map catalogue.</summary>
public static class SwvenPakApproval
{
    public const string ConfigPath = "MMOGame/Config/00000.pak";
    public const string ReceiptPath = ".launcher-update-state/config-pak.json";
    public const string SceneSha256 = "C001AB627350C120530401AF509756CB42D3387A7B4CC5470B331C2423870D1A";
    public sealed record Receipt(int Version, long Length, string Sha256, string SceneSha256) { public Receipt() : this(0, 0L, "", "") { } }
    public static bool IsConfig(string root, string path) =>
        Path.GetFullPath(path).Equals(Path.GetFullPath(Path.Combine(root, ConfigPath)), StringComparison.OrdinalIgnoreCase);
    public static string Hash(string path) { using var s = File.OpenRead(path); return Convert.ToHexString(SHA256.HashData(s)); }
    public static void VerifyScene(string pak)
    {
        using var archive = new SwvenPakArchive(pak);
        var bytes = archive.Read("scene.txt") ?? throw new InvalidDataException("配置 PAK 缺少 scene.txt。");
        if (Convert.ToHexString(SHA256.HashData(bytes)) != SceneSha256)
            throw new InvalidDataException("scene.txt 与当前进场适配不匹配，地图配置更新须配套更新登录器组件。");
    }
    public static Receipt Describe(string pak)
    {
        using var guard = new FileStream(pak, FileMode.Open, FileAccess.Read, FileShare.Read);
        VerifyScene(pak);
        return new Receipt(1, guard.Length, Convert.ToHexString(SHA256.HashData(guard)), SceneSha256);
    }
    public static bool IsApproved(string root)
    {
        var pak = ClientPath(root, ConfigPath); var receipt = ClientPath(root, ReceiptPath);
        if (!File.Exists(receipt)) return false;
        try
        {
            if (new FileInfo(receipt).Length > 4096) return false;
            var expected = JsonSerializer.Deserialize<Receipt>(File.ReadAllText(receipt));
            return expected is not null && expected.Version == 1 && expected == Describe(pak);
        }
        catch (Exception e) when (e is IOException or JsonException or InvalidDataException or UnauthorizedAccessException) { return false; }
    }
    // Shared by the standalone helper; reject links as well as escaping paths.
    private static string ClientPath(string root, string relative)
    {
        root = Path.GetFullPath(root).TrimEnd(Path.DirectorySeparatorChar) + Path.DirectorySeparatorChar;
        var path = Path.GetFullPath(Path.Combine(root, relative));
        if (!path.StartsWith(root, StringComparison.OrdinalIgnoreCase)) throw new InvalidDataException("PAK 路径越界。");
        for (var p = path; p is not null && p.Length >= root.Length; p = Path.GetDirectoryName(p))
            if ((File.Exists(p) || Directory.Exists(p)) && (File.GetAttributes(p) & FileAttributes.ReparsePoint) != 0)
                throw new InvalidDataException("PAK 路径经过链接。");
        return path;
    }
}

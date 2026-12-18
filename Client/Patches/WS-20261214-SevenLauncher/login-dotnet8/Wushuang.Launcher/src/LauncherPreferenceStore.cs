using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using Wushuang.Launcher.Core;

namespace Wushuang.Launcher;

public static class LauncherPreferenceStore
{
    private static readonly byte[] Header = Encoding.ASCII.GetBytes("WSPF1");
    private static readonly byte[] Entropy = Encoding.UTF8.GetBytes("CQYH.WsLauncher.Preferences.v1");
    private sealed class Preferences
    {
        public string ClientRoot { get; set; } = "";
        public string PromotionUuid { get; set; } = "";
        public string LaunchMode { get; set; } = "Auto";
        public int NetworkTimeoutSeconds { get; set; } = 15;
    }
    public static string GetPath(string installationDirectory)
    {
        var normalized = Path.GetFullPath(installationDirectory).TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar).ToUpperInvariant();
        var identity = Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(normalized)))[..20];
        return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "CQYH", "WsLauncher", identity, "preferences.dat");
    }
    public static LauncherSettings Load(string path, string? legacyJsonPath = null)
    {
        if (!File.Exists(path))
        {
            var initial = legacyJsonPath is not null && File.Exists(legacyJsonPath) ? LauncherSettings.Load(legacyJsonPath) : new LauncherSettings();
            Save(path, initial);
            if (legacyJsonPath is not null) LauncherMetadataFiles.HideIfExists(legacyJsonPath);
            return initial;
        }
        if (new FileInfo(path).Length > 65536) throw new InvalidDataException("本机登录器偏好文件大小无效。");
        var stored = File.ReadAllBytes(path);
        if (!stored.AsSpan().StartsWith(Header)) throw new InvalidDataException("本机登录器偏好格式无效。");
        var plain = ProtectedData.Unprotect(stored[Header.Length..], Entropy, DataProtectionScope.CurrentUser);
        try
        {
            var value = JsonSerializer.Deserialize<Preferences>(plain) ?? throw new InvalidDataException("本机登录器偏好无效。");
            return new LauncherSettings { ClientRoot = value.ClientRoot, PromotionUuid = value.PromotionUuid, LaunchMode = value.LaunchMode, NetworkTimeoutSeconds = value.NetworkTimeoutSeconds };
        }
        finally { CryptographicOperations.ZeroMemory(plain); }
    }
    public static void Save(string path, LauncherSettings settings)
    {
        var plain = JsonSerializer.SerializeToUtf8Bytes(new Preferences { ClientRoot = settings.ClientRoot, PromotionUuid = settings.PromotionUuid, LaunchMode = settings.LaunchMode, NetworkTimeoutSeconds = settings.NetworkTimeoutSeconds });
        byte[] protectedBytes;
        try { protectedBytes = ProtectedData.Protect(plain, Entropy, DataProtectionScope.CurrentUser); }
        finally { CryptographicOperations.ZeroMemory(plain); }
        var full = Path.GetFullPath(path); Directory.CreateDirectory(Path.GetDirectoryName(full)!);
        var temporary = full + "." + Guid.NewGuid().ToString("N") + ".tmp";
        try
        {
            File.WriteAllBytes(temporary, Header.Concat(protectedBytes).ToArray());
            LauncherMetadataFiles.MoveReplacingPreservingHidden(temporary, full);
        }
        finally { if (File.Exists(temporary)) File.Delete(temporary); }
    }
}

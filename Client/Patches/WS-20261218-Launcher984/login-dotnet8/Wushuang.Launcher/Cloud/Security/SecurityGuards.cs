using System.Net;
using System.Net.Sockets;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;

namespace LanzouDownloader.Security;

public static partial class PathSanitizer
{
    private static readonly HashSet<string> WindowsReservedNames = new(StringComparer.OrdinalIgnoreCase)
    {
        "CON", "PRN", "AUX", "NUL",
        "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9",
        "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"
    };

    private static readonly char[] InvalidChars = Path.GetInvalidFileNameChars()
        .Concat(new[] { '<', '>', ':', '"', '/', '\\', '|', '?', '*' })
        .Distinct()
        .ToArray();

    public static string SanitizeSegment(string? segment, string fallback = "unnamed")
    {
        if (string.IsNullOrWhiteSpace(segment))
            return fallback;

        var cleaned = new StringBuilder(segment.Length);
        foreach (var ch in segment.Trim())
        {
            if (ch < 32 || Array.IndexOf(InvalidChars, ch) >= 0)
            {
                cleaned.Append('_');
            }
            else
            {
                cleaned.Append(ch);
            }
        }

        var result = cleaned.ToString().Trim().TrimEnd('.');
        if (string.IsNullOrWhiteSpace(result) || result == "." || result == "..")
            return fallback;

        var baseName = Path.GetFileNameWithoutExtension(result);
        if (WindowsReservedNames.Contains(result) || WindowsReservedNames.Contains(baseName))
        {
            result = "_" + result;
        }

        if (result.Length > 180)
        {
            var ext = Path.GetExtension(result);
            var maxStem = Math.Max(16, 180 - ext.Length);
            result = result[..Math.Min(result.Length, maxStem)] + ext;
        }

        return result;
    }

    public static string SanitizeRelativePath(string? relativePath, string fallbackFileName = "download.bin")
    {
        if (string.IsNullOrWhiteSpace(relativePath))
            return SanitizeSegment(fallbackFileName, "download.bin");

        var normalized = relativePath.Replace('\\', '/');
        var rawSegments = normalized.Split('/', StringSplitOptions.RemoveEmptyEntries);
        var safeSegments = new List<string>(rawSegments.Length);

        foreach (var raw in rawSegments)
        {
            var trimmed = raw.Trim();
            if (trimmed is "" or "." or "..")
                continue;
            // Reject drive letter prefix like C:
            if (trimmed.Length >= 2 && char.IsLetter(trimmed[0]) && trimmed[1] == ':')
            {
                trimmed = trimmed[2..].TrimStart(':');
                if (string.IsNullOrWhiteSpace(trimmed))
                    continue;
            }
            safeSegments.Add(SanitizeSegment(trimmed));
        }

        if (safeSegments.Count == 0)
            return SanitizeSegment(fallbackFileName, "download.bin");

        return Path.Combine(safeSegments.ToArray());
    }

    public static string ResolveSafeTargetPath(string downloadRoot, string? relativePath, string fallbackFileName = "download.bin")
    {
        if (string.IsNullOrWhiteSpace(downloadRoot))
            throw new ArgumentException("Download directory cannot be empty.", nameof(downloadRoot));

        var fullRoot = Path.GetFullPath(downloadRoot);
        var rootWithSep = fullRoot.EndsWith(Path.DirectorySeparatorChar)
            ? fullRoot
            : fullRoot + Path.DirectorySeparatorChar;

        var safeRel = SanitizeRelativePath(relativePath, fallbackFileName);
        var combined = Path.GetFullPath(Path.Combine(fullRoot, safeRel));

        var comparison = OperatingSystem.IsWindows()
            ? StringComparison.OrdinalIgnoreCase
            : StringComparison.Ordinal;

        if (!combined.StartsWith(rootWithSep, comparison))
        {
            throw new SecurityException($"Blocked path traversal attempt: {relativePath}");
        }

        return combined;
    }
}

public sealed class SecurityException : Exception
{
    public SecurityException(string message) : base(message) { }
}

public static class UrlSecurityValidator
{
    public static async Task<Uri> ValidateExternalHttpUrlAsync(
        string rawUrl,
        bool allowLoopbackForTesting,
        CancellationToken cancellationToken = default)
    {
        if (string.IsNullOrWhiteSpace(rawUrl))
            throw new SecurityException("URL 不能为空");

        if (!Uri.TryCreate(rawUrl.Trim(), UriKind.Absolute, out var uri))
            throw new SecurityException("URL 格式无效");

        if (!string.Equals(uri.Scheme, Uri.UriSchemeHttp, StringComparison.OrdinalIgnoreCase) &&
            !string.Equals(uri.Scheme, Uri.UriSchemeHttps, StringComparison.OrdinalIgnoreCase))
        {
            throw new SecurityException($"不允许的协议: {uri.Scheme}");
        }

        if (!string.IsNullOrEmpty(uri.UserInfo))
            throw new SecurityException("URL 不允许包含嵌入凭据");

        if (string.IsNullOrWhiteSpace(uri.Host))
            throw new SecurityException("URL 缺少主机名");

        var host = uri.DnsSafeHost;

        if (IPAddress.TryParse(host, out var literalIp))
        {
            ValidateIpAddress(literalIp, allowLoopbackForTesting);
            return uri;
        }

        if (string.Equals(host, "localhost", StringComparison.OrdinalIgnoreCase) ||
            host.EndsWith(".localhost", StringComparison.OrdinalIgnoreCase) ||
            host.EndsWith(".local", StringComparison.OrdinalIgnoreCase) ||
            host.EndsWith(".internal", StringComparison.OrdinalIgnoreCase))
        {
            if (!allowLoopbackForTesting)
                throw new SecurityException($"拒绝访问内部主机名: {host}");
            return uri;
        }

        IPAddress[] addresses;
        try
        {
            addresses = await Dns.GetHostAddressesAsync(host, cancellationToken);
        }
        catch (SocketException ex)
        {
            throw new SecurityException($"域名解析失败 ({host}): {ex.Message}");
        }

        if (addresses.Length == 0)
            throw new SecurityException($"域名未返回 IP 地址: {host}");

        foreach (var addr in addresses)
        {
            ValidateIpAddress(addr, allowLoopbackForTesting);
        }

        return uri;
    }

    public static void ValidateIpAddress(IPAddress ip, bool allowLoopbackForTesting)
    {
        if (ip.IsIPv4MappedToIPv6)
            ip = ip.MapToIPv4();

        if (IPAddress.IsLoopback(ip))
        {
            if (!allowLoopbackForTesting)
                throw new SecurityException("SSRF 防护拦截：禁止访问回环地址");
            return;
        }

        if (ip.AddressFamily == AddressFamily.InterNetwork)
        {
            var b = ip.GetAddressBytes();
            bool isBlocked =
                b[0] == 0 || // 0.0.0.0/8
                b[0] == 10 || // 10.0.0.0/8
                (b[0] == 100 && b[1] >= 64 && b[1] <= 127) || // 100.64.0.0/10 CGNAT
                b[0] == 127 || // 127.0.0.0/8
                (b[0] == 169 && b[1] == 254) || // 169.254.0.0/16 link-local / cloud metadata
                (b[0] == 172 && b[1] >= 16 && b[1] <= 31) || // 172.16.0.0/12
                (b[0] == 192 && b[1] == 0 && b[2] == 0) || // 192.0.0.0/24
                (b[0] == 192 && b[1] == 168) || // 192.168.0.0/16
                (b[0] == 198 && (b[1] == 18 || b[1] == 19)) || // benchmark
                b[0] >= 224; // multicast / reserved

            if (isBlocked)
                throw new SecurityException($"SSRF 防护拦截：禁止访问内网或保留 IP ({ip})");
        }
        else if (ip.AddressFamily == AddressFamily.InterNetworkV6)
        {
            var b = ip.GetAddressBytes();
            bool isUniqueLocal = (b[0] & 0xFE) == 0xFC; // fc00::/7
            bool isUnspecified = ip.Equals(IPAddress.IPv6None) || ip.Equals(IPAddress.IPv6Any);
            if (isUnspecified || ip.IsIPv6LinkLocal || ip.IsIPv6SiteLocal || ip.IsIPv6Multicast || isUniqueLocal)
            {
                throw new SecurityException($"SSRF 防护拦截：禁止访问内网或保留 IPv6 地址 ({ip})");
            }
        }
    }
}

public sealed class SecretProtector
{
    private readonly byte[] _key;

    public SecretProtector(string dataDirectory)
    {
        Directory.CreateDirectory(dataDirectory);
        var keyFile = Path.Combine(dataDirectory, ".secret.key");
        if (File.Exists(keyFile))
        {
            var b64 = File.ReadAllText(keyFile, Encoding.UTF8).Trim();
            _key = Convert.FromBase64String(b64);
        }
        else
        {
            _key = RandomNumberGenerator.GetBytes(32);
            File.WriteAllText(keyFile, Convert.ToBase64String(_key), Encoding.UTF8);
        }
    }

    public string? Protect(string? plaintext)
    {
        if (string.IsNullOrEmpty(plaintext))
            return null;

        var plainBytes = Encoding.UTF8.GetBytes(plaintext);
        var nonce = RandomNumberGenerator.GetBytes(12);
        var cipherBytes = new byte[plainBytes.Length];
        var tag = new byte[16];

        using var aes = new AesGcm(_key, 16);
        aes.Encrypt(nonce, plainBytes, cipherBytes, tag);

        var combined = new byte[12 + 16 + cipherBytes.Length];
        Buffer.BlockCopy(nonce, 0, combined, 0, 12);
        Buffer.BlockCopy(tag, 0, combined, 12, 16);
        Buffer.BlockCopy(cipherBytes, 0, combined, 28, cipherBytes.Length);
        return "v1:" + Convert.ToBase64String(combined);
    }

    public string? Unprotect(string? protectedText)
    {
        if (string.IsNullOrWhiteSpace(protectedText))
            return null;

        if (!protectedText.StartsWith("v1:", StringComparison.Ordinal))
            return null;

        var combined = Convert.FromBase64String(protectedText[3..]);
        if (combined.Length < 28)
            return null;

        var nonce = combined.AsSpan(0, 12);
        var tag = combined.AsSpan(12, 16);
        var cipherBytes = combined.AsSpan(28);
        var plainBytes = new byte[cipherBytes.Length];

        using var aes = new AesGcm(_key, 16);
        aes.Decrypt(nonce, cipherBytes, tag, plainBytes);
        return Encoding.UTF8.GetString(plainBytes);
    }
}

public static partial class LogRedactor
{
    [GeneratedRegex(@"(?i)(?<key>(?:auth|downloadId|timestamp|sign|wp_sign|signs|websignkey|sg|p|pwd|code|passcode|appToken|token|Cookie|Authorization)\s*[=:]\s*)(?<val>[^&\s;""']+)", RegexOptions.Compiled)]
    private static partial Regex SensitiveParamRegex();

    public static string Redact(string? input)
    {
        if (string.IsNullOrEmpty(input))
            return string.Empty;

        return SensitiveParamRegex().Replace(input, "${key}[REDACTED]");
    }
}

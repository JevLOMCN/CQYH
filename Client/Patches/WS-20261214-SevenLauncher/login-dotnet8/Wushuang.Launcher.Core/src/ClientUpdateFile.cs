using System.Text.RegularExpressions;

namespace Wushuang.Launcher.Core;

public sealed class ClientUpdateFile(
    string url,
    string directory,
    string fileName,
    string md5,
    string extractDirectory = "",
    string ownerServer = "")
{
    public string Url { get; } = url;
    public string Directory { get; } = directory;
    public string FileName { get; } = fileName;
    public string Md5 { get; } = md5;
    public string ExtractDirectory { get; } = extractDirectory;
    public string OwnerServer { get; } = ownerServer;

    public bool IsPakEntry => Directory.StartsWith("pak:", StringComparison.OrdinalIgnoreCase);
    public string PakRelativePath => IsPakEntry ? Directory[4..] : throw new InvalidOperationException();
    public bool PakPlain => IsPakEntry && ExtractDirectory.Equals("plain", StringComparison.OrdinalIgnoreCase);
    public static ClientUpdateFile Parse(string line)
    {
        var parts = line.Split('|').Select(static p => p.Trim()).ToArray();
        if (parts.Length is < 3 or > 5)
            throw new FormatException("更新项格式为 URL|安装目录|文件名|MD5，可加第五列 ZIP 解压目录。");

        var urlText = parts[0];
        var ownerServer = "";
        if (urlText.StartsWith('@'))
        {
            var colon = urlText.IndexOf(':');
            if (colon <= 1)
                throw new FormatException("区服专属更新格式应为 @区服标识:http://...。");
            ownerServer = urlText[1..colon];
            urlText = urlText[(colon + 1)..];
        }

        if (!Uri.TryCreate(urlText, UriKind.Absolute, out var uri)
            || uri.Scheme is not ("http" or "https"))
        {
            throw new FormatException("更新地址必须为 HTTP 或 HTTPS。");
        }

        string directory;
        string fileName;
        string md5;
        var extract = "";

        if (parts.Length == 3)
        {
            var path = parts[1].Replace('\\', '/');
            var slash = path.LastIndexOf('/');
            directory = slash < 0 ? "." : path[..slash];
            fileName = slash < 0 ? path : path[(slash + 1)..];
            md5 = parts[2];
        }
        else
        {
            directory = parts[1];
            fileName = parts[2];
            md5 = parts[3];
            extract = parts.Length == 5 ? parts[4] : "";
        }

        if (!Regex.IsMatch(md5, "^[a-fA-F0-9]{32}$"))
            throw new FormatException("MD5 必须为 32 位十六进制字符。");

        if (directory.StartsWith("pak:", StringComparison.OrdinalIgnoreCase))
        {
            var pakPath = directory[4..].Replace('\\', '/');
            if (parts.Length != 5 || !(extract.Equals("plain", StringComparison.OrdinalIgnoreCase) || extract.Equals("cipher", StringComparison.OrdinalIgnoreCase)))
                throw new FormatException("PAK 更新格式：URL|pak:包相对路径|包内文件路径|MD5|plain 或 cipher。");
            if (!pakPath.EndsWith(".pak", StringComparison.OrdinalIgnoreCase) || pakPath.StartsWith('/') || pakPath.Contains(':')
                || pakPath.Split('/').Any(p => p.Length == 0 || p is "." or ".."))
                throw new FormatException("PAK 必须是客户端内的 .pak 相对路径。");
            fileName = SwvenPakArchive.EntryName(fileName);
            return new ClientUpdateFile(uri.AbsoluteUri, "pak:" + pakPath, fileName, md5.ToUpperInvariant(), extract.ToLowerInvariant(), ownerServer);
        }

        if (fileName.Length == 0
            || fileName.IndexOfAny(['/', '\\', ':']) >= 0
            || fileName is "." or "..")
        {
            throw new FormatException("文件名必须为单独的文件名，目录放在安装目录列。");
        }

        if (directory.StartsWith("0-", StringComparison.Ordinal))
            throw new FormatException("当前版本不支持旧登录器自更新条目。");

        return new ClientUpdateFile(uri.AbsoluteUri, directory, fileName, md5.ToUpperInvariant(), extract, ownerServer);
    }
}

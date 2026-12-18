using System.Text;

namespace Wushuang.Launcher.Core;

public sealed class ServerListService(HttpClient http)
{
    public async Task<ServerListResult> LoadAsync(string url, CancellationToken cancellationToken, string listKey = "")
    {
        byte[] bytes;
        if (LauncherSettings.TryResolveLocalListPath(url, out var localPath))
        {
            bytes = await File.ReadAllBytesAsync(localPath, cancellationToken).ConfigureAwait(false);
        }
        else
        {
            using var response = await http.GetAsync(url, HttpCompletionOption.ResponseHeadersRead, cancellationToken)
                .ConfigureAwait(false);
            response.EnsureSuccessStatusCode();
            if (response.Content.Headers.ContentLength > 2_097_152)
                throw new InvalidDataException("列表文件超过 2 MB。");

            await using var stream = await response.Content.ReadAsStreamAsync(cancellationToken).ConfigureAwait(false);
            using var ms = new MemoryStream();
            var buffer = new byte[8192];
            int read;
            while ((read = await stream.ReadAsync(buffer, cancellationToken).ConfigureAwait(false)) > 0)
            {
                if (ms.Length + read > 2_097_152)
                    throw new InvalidDataException("列表文件超过 2 MB。");
                ms.Write(buffer, 0, read);
            }

            bytes = ms.ToArray();
        }

        if (bytes.Length > 2_097_152)
            throw new InvalidDataException("列表文件超过 2 MB。");

        return Parse(LegacyListEncryption.DecodeList(Decode(bytes), listKey));
    }

    public static string Decode(byte[] bytes)
    {
        Encoding.RegisterProvider(CodePagesEncodingProvider.Instance);
        if (bytes.Length >= 2 && bytes[0] == 0xFF && bytes[1] == 0xFE)
            return Encoding.Unicode.GetString(bytes, 2, bytes.Length - 2);
        if (bytes.Length >= 2 && bytes[0] == 0xFE && bytes[1] == 0xFF)
            return Encoding.BigEndianUnicode.GetString(bytes, 2, bytes.Length - 2);

        try
        {
            return new UTF8Encoding(false, true).GetString(bytes).TrimStart('\ufeff');
        }
        catch (DecoderFallbackException)
        {
            return Encoding.GetEncoding("GB18030").GetString(bytes);
        }
    }

    public static ServerListResult Parse(string text)
    {
        var servers = new List<GameServer>();
        var updates = new List<ClientUpdateFile>();
        var links = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        string section = "";
        string? accountServer = null;
        var lineNo = 0;

        foreach (var raw in text.Split('\n'))
        {
            lineNo++;
            var line = raw.Trim().TrimStart('\ufeff');
            if (line.Length == 0 || line.StartsWith(';') || line.StartsWith('#') || line.StartsWith("//"))
                continue;

            if (line.StartsWith('[') && line.EndsWith(']'))
            {
                section = line[1..^1];
                continue;
            }

            // INI endpoints and realm rows may carry whitespace-separated ; comments.
            // Do not strip links/update URLs: their query/path may legitimately contain ;.
            if (section is "服务器列表" or "登录设置")
            {
                for (var i = 1; i < line.Length; i++)
                {
                    if (line[i] == ';' && char.IsWhiteSpace(line[i - 1]))
                    {
                        line = line[..i].TrimEnd();
                        break;
                    }
                }
            }

            if (section == "更新列表")
            {
                try
                {
                    updates.Add(ClientUpdateFile.Parse(line));
                }
                catch (Exception ex) when (ex is FormatException or ArgumentException)
                {
                    throw new InvalidDataException($"更新列表第 {lineNo} 行无效：{ex.Message}", ex);
                }
                continue;
            }

            if (section is "链接信息" or "登录设置")
            {
                var eq = line.IndexOf('=');
                if (eq > 0
                    && Uri.TryCreate(line[(eq + 1)..].Trim(), UriKind.Absolute, out var link)
                    && link.Scheme is "http" or "https")
                {
                    links[line[..eq].Trim()] = link.AbsoluteUri;
                }

                if (eq > 0)
                {
                    var key = line[..eq].Trim();
                    if (key is "AccountSrvHost" or "AccountServer" or "账号服务器")
                    {
                        accountServer = line[(eq + 1)..].Trim();
                        ServerEndpoint.Parse(accountServer);
                    }
                }
            }

            if (section != "服务器列表")
                continue;

            var cols = line.Split('|');
            if (cols.Length < 4)
                throw new InvalidDataException($"列表第 {lineNo} 行缺少字段。");

            if (cols.Length >= 9 && cols.Length < 10)
            {
                var flag = cols[8].Trim().ToLowerInvariant();
                if (flag is "false" or "0")
                    continue;
            }

            try
            {
                var areaId = 1;
                var serverGroup = 1;
                if (cols.Length >= 10)
                {
                    if (cols[9].Trim().ToLowerInvariant() is "false" or "0") continue;
                    if (!int.TryParse(cols[7], out areaId) || areaId is < 1 or > 1023
                        || !int.TryParse(cols[8], out serverGroup) || serverGroup is < 0 or > 31)
                        throw new FormatException("区服 AreaId/GroupId 无效。");
                }
                var name = cols[1].Trim();
                var display = cols[2].Trim();
                if (name.Length == 0)
                    throw new FormatException("区服名为空。");

                var endpoint = ServerEndpoint.Parse(cols[3]);
                int? hookPort = null;
                int? ticketPort = null;
                if (cols.Length >= 10)
                {
                    if (cols.Length >= 11 && int.TryParse(cols[10].Trim(), out var hp) && hp is > 0 and <= 65535)
                        hookPort = hp;
                    if (cols.Length >= 12 && int.TryParse(cols[11].Trim(), out var tp) && tp is > 0 and <= 65535)
                        ticketPort = tp;
                }
                else
                {
                    if (cols.Length >= 5 && int.TryParse(cols[4].Trim(), out var hp) && hp is > 0 and <= 65535)
                        hookPort = hp;
                    if (cols.Length >= 6 && int.TryParse(cols[5].Trim(), out var tp) && tp is > 0 and <= 65535)
                        ticketPort = tp;
                }

                servers.Add(new GameServer(
                    cols[0].Trim(),
                    name,
                    display.Length == 0 ? name : display,
                    endpoint,
                    areaId,
                    serverGroup,
                    hookPort,
                    ticketPort));
            }
            catch (FormatException ex)
            {
                throw new InvalidDataException($"列表第 {lineNo} 行无效：{ex.Message}", ex);
            }
        }

        if (servers.Count == 0)
            throw new InvalidDataException("列表中没有可用区服。需要 [服务器列表] 和以 | 分隔的区服记录。");

        return new ServerListResult(servers, accountServer)
        {
            Updates = updates,
            Links = links
        };
    }
}

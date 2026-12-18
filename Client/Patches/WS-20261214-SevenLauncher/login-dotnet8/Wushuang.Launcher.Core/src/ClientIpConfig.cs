using System.Text;

namespace Wushuang.Launcher.Core;

/// <summary>
/// 同步 list 区服到客户端 MMOGame\Config\IP.ini（加密）。
/// 游戏内「服务器选择」下拉读取的是该文件的 LoginServerName，不是 list.txt 本身。
/// 明文须为 GBK/GB18030（与库存 IP.ini 一致）；UTF-8 会在游戏内显示乱码。
/// </summary>
public static class ClientIpConfig
{
    // 与 ConfigCryptoTool 官方默认密钥一致（256 字节替换密码）
    private const string EncodeKeyBase64 =
        "PO2GkT+ALzNf1+Q9MblO8k2xb+FwtdRWwLK8GuWJSEvLW8JVjZ2m+c5CSvTscgMCdhIgJFBgGNtdQdnGZa7/hzd1o0/1WtgWYwqbWSFoOxUOIwtrboofdMHKiyhAfcygKoEPagHoDHjcyNJz84Lg1dqQyRMijmQQJaQ+LvrPRBG6ep6lvwnHrxxYXKiiNO6cBGnrfJmYlsTNmqx38d39U3n870mfBbM2UYVDq72PGZfpuDmnHg1/9x0p5xSSiADfZ+OTbVJxFyvwvizRt2IytuZFOsW7e5SDVJUITF41G7SwhKr+MK1mBtZh3vvibC32JupHw6mhjNP40Ac4fidXRg==";

    private static readonly Lazy<(byte[] Encode, byte[] Decode)> Tables = new(BuildTables);
    private static readonly Encoding Gbk = CreateGbk();

    private static Encoding CreateGbk()
    {
        Encoding.RegisterProvider(CodePagesEncodingProvider.Instance);
        return Encoding.GetEncoding(936);
    }

    public static string ResolveIpIniPath(string clientRoot) =>
        Path.Combine(clientRoot, "MMOGame", "Config", "IP.ini");

    internal static IEnumerable<string> EnumerateIpIniTargets(string clientRoot, string documentsGameFolder)
    {
        var sourceRelease = LauncherSettings.IsSourceReleaseClient(clientRoot);
        yield return ResolveIpIniPath(clientRoot);
        if (sourceRelease)
            yield break;

        var docsRoot = Environment.GetFolderPath(Environment.SpecialFolder.Personal);
        if (string.IsNullOrEmpty(docsRoot))
            yield break;

        var myGames = Path.Combine(docsRoot, "My Games");
        if (!string.IsNullOrWhiteSpace(documentsGameFolder))
        {
            yield return Path.Combine(myGames, documentsGameFolder.Trim(),
                "MMOGame", "Config", "IP.ini");
        }

        foreach (var name in new[] { "CQYH3D", "CQYH_3D", "JJMir3D", "SS_CQYH3D", "Mir3D" })
        {
            var cfg = Path.Combine(myGames, name, "MMOGame", "Config");
            if (Directory.Exists(cfg))
                yield return Path.Combine(cfg, "IP.ini");
        }
    }

    /// <summary>轨道 B：写本地 list 区服前，把现有 IP.ini 备份为 IP.ini.cef.bak（便于 RestoreCefIpIni 还原轨道 A）。</summary>
    public static void BackupIpIniForCefRestore(string clientRoot, Action<string>? log = null)
    {
        foreach (var path in EnumerateIpIniTargets(clientRoot, ""))
        {
            if (!File.Exists(path))
                continue;
            var bak = path + ".cef.bak";
            if (File.Exists(bak))
                continue;
            try
            {
                File.Copy(path, bak, overwrite: false);
                log?.Invoke("已备份 CEF 轨 IP.ini：" + bak);
            }
            catch
            {
                /* ignore */
            }
        }
    }

    /// <summary>
    /// 复古传永本地轨：对齐第三方 CEF 进门语义（ConnectBS=FALSE + 完整 QURL），仅替换区列表为 list 区服。
    /// </summary>
    public static void SyncLocalTrackFromServers(
        string clientRoot,
        IReadOnlyList<GameServer> servers,
        Action<string>? log = null,
        string documentsGameFolder = "")
    {
        BackupIpIniForCefRestore(clientRoot, log);
        SyncCefAlignedFromServers(clientRoot, servers, log, documentsGameFolder);
    }

    /// <summary>zcode 天龙 BS→Gate 专用：ConnectBS=TRUE + LoginServerPort=list 端口。</summary>
    public static void SyncZcodeBalanceServerFromServers(
        string clientRoot,
        IReadOnlyList<GameServer> servers,
        Action<string>? log = null,
        string documentsGameFolder = "")
    {
        BackupIpIniForCefRestore(clientRoot, log);
        SyncFromServers(clientRoot, servers, log, documentsGameFolder);
    }

    public static void SyncCefAlignedFromServers(
        string clientRoot,
        IReadOnlyList<GameServer> servers,
        Action<string>? log = null,
        string documentsGameFolder = "")
    {
        if (servers.Count == 0)
            throw new InvalidOperationException("没有可写入的区服。");

        var plain = BuildCefAlignedPlaintext(servers);
        WritePlaintextToAllTargets(clientRoot, plain, servers.Count, log, documentsGameFolder,
            "ConnectBS=False（CEF 第三方进门语义）");
    }

    private static void WritePlaintextToAllTargets(
        string clientRoot,
        string plain,
        int serverCount,
        Action<string>? log,
        string documentsGameFolder,
        string modeLabel)
    {
        var sourceRelease = LauncherSettings.IsSourceReleaseClient(clientRoot);
        var swven = SwvenClientCrypto.IsSwvenClient(clientRoot);
        var plainBytes = Gbk.GetBytes(plain);
        byte[] encoded;
        if (sourceRelease)
            encoded = plainBytes;
        else if (swven)
            encoded = SwvenClientCrypto.EncryptIpIniForClient(clientRoot, plainBytes, log);
        else
            encoded = Encrypt(plainBytes);

        var targets = EnumerateIpIniTargets(clientRoot, documentsGameFolder).ToList();
        var written = new List<string>();
        foreach (var path in targets.Distinct(StringComparer.OrdinalIgnoreCase))
        {
            WriteEncrypted(path, encoded);
            written.Add(path);
        }

        log?.Invoke(
            $"已同步 {serverCount} 个区服到 IP.ini（{modeLabel}）：{string.Join(" | ", written)}");
    }

    public static void SyncFromServers(
        string clientRoot,
        IReadOnlyList<GameServer> servers,
        Action<string>? log = null,
        string documentsGameFolder = "")
    {
        if (servers.Count == 0)
            throw new InvalidOperationException("没有可写入的区服。");

        var plain = BuildZcodePlaintext(servers);
        WritePlaintextToAllTargets(clientRoot, plain, servers.Count, log, documentsGameFolder,
            "ConnectBS=True（zcode BS→Gate）");
    }

    private static void WriteEncrypted(string path, byte[] encoded)
    {
        var dir = Path.GetDirectoryName(path)!;
        Directory.CreateDirectory(dir);

        if (File.Exists(path))
        {
            try { File.Copy(path, path + ".bak-launcher", overwrite: true); }
            catch { /* ignore */ }
        }

        var tmp = path + "." + Guid.NewGuid().ToString("N") + ".tmp";
        try
        {
            File.WriteAllBytes(tmp, encoded);
            File.Move(tmp, path, overwrite: true);
        }
        finally
        {
            if (File.Exists(tmp))
                File.Delete(tmp);
        }
    }

    public static string BuildCefAlignedPlaintext(IReadOnlyList<GameServer> servers)
    {
        if (servers.Count == 0)
            throw new InvalidOperationException("没有可写入的区服。");

        var sb = new StringBuilder();
        sb.AppendLine("[SDOLogin]");
        sb.AppendLine();
        sb.AppendLine("[LoginIP]");
        sb.AppendLine("ConnectBS=FALSE");
        // 与库存 CEF 模板一致：进门端口以命令行 -wegame 为准；ini 内为 Gate 展示端口。
        sb.AppendLine("LoginServerPort=8702");
        sb.AppendLine();
        foreach (var s in servers)
        {
            var name = SanitizeIni(s.DisplayName);
            if (name.Length == 0)
                name = SanitizeIni(s.Name);
            sb.AppendLine($"LoginServerIP=\"{s.Endpoint.Host}\"");
            sb.AppendLine($"LoginServerName=\"{name}\"");
            sb.AppendLine();
        }

        var qurl = TryLoadQUrlSectionFromReference();
        if (qurl.Length > 0)
            sb.Append(qurl);
        else
        {
            sb.AppendLine("[QURL]");
            sb.AppendLine("urlRechargeYuanBao=https://pay.sdo.com/item/SDG-991002359");
            sb.AppendLine("urlSellYuanBao=http://cas.sdo.com/cas/login");
            sb.AppendLine("qsurvey=http://127.0.0.1");
            sb.AppendLine("bugsubmit=http://127.0.0.1");
            sb.AppendLine("urlquit=http://127.0.0.1");
            sb.AppendLine("urllaunch=http://127.0.0.1");
        }

        return sb.ToString();
    }

    public static string BuildZcodePlaintext(IReadOnlyList<GameServer> servers)
    {
        if (servers.Count == 0 || servers.Select(s => s.Endpoint.Port).Distinct().Count() != 1)
            throw new InvalidOperationException("IP.ini 仅支持一个入口端口，请按登录器所选区服生成。");
        var sb = new StringBuilder();
        sb.AppendLine("[SDOLogin]");
        sb.AppendLine();
        sb.AppendLine("[LoginIP]");
        sb.AppendLine("ConnectBS=TRUE");
        sb.AppendLine($"LoginServerPort={servers[0].Endpoint.Port}");
        sb.AppendLine();
        foreach (var s in servers)
        {
            var name = SanitizeIni(s.DisplayName);
            if (name.Length == 0)
                name = SanitizeIni(s.Name);
            sb.AppendLine($"LoginServerIP=\"{s.Endpoint.Host}\"");
            sb.AppendLine($"LoginServerName=\"{name}\"");
            sb.AppendLine();
        }

        sb.AppendLine("[QURL]");
        sb.AppendLine("urlRechargeYuanBao=https://pay.sdo.com/item/SDG-991002359");
        sb.AppendLine("urlSellYuanBao=http://cas.sdo.com/cas/login");
        sb.AppendLine("qsurvey=http://127.0.0.1");
        sb.AppendLine("bugsubmit=http://127.0.0.1");
        sb.AppendLine("urlquit=http://127.0.0.1");
        sb.AppendLine("urllaunch=http://127.0.0.1");
        return sb.ToString();
    }

    /// <summary>兼容旧名。</summary>
    public static string BuildPlaintext(IReadOnlyList<GameServer> servers) => BuildZcodePlaintext(servers);

    private static string TryLoadQUrlSectionFromReference()
    {
        foreach (var path in new[]
                 {
                     @"C:\CQYH\00000\IP.ini",
                     Path.Combine(AppContext.BaseDirectory, "IP.ini.cef-reference")
                 })
        {
            if (!File.Exists(path))
                continue;
            try
            {
                var text = File.ReadAllText(path, Gbk);
                var idx = text.IndexOf("[QURL]", StringComparison.OrdinalIgnoreCase);
                if (idx < 0)
                    continue;
                return text[idx..].TrimEnd() + Environment.NewLine;
            }
            catch
            {
                /* next */
            }
        }

        return "";
    }

    private static string SanitizeIni(string value)
    {
        value ??= "";
        return value.Replace("\"", "", StringComparison.Ordinal)
            .Replace("\r", "", StringComparison.Ordinal)
            .Replace("\n", "", StringComparison.Ordinal)
            .Trim();
    }

    private static (byte[] Encode, byte[] Decode) BuildTables()
    {
        var encode = Convert.FromBase64String(EncodeKeyBase64);
        if (encode.Length != 256)
            throw new InvalidDataException("IP.ini 密钥无效。");
        var decode = new byte[256];
        for (var i = 0; i < 256; i++)
            decode[encode[i]] = (byte)i;
        return (encode, decode);
    }

    public static byte[] Encrypt(ReadOnlySpan<byte> plain)
    {
        var encode = Tables.Value.Encode;
        var output = new byte[plain.Length];
        for (var i = 0; i < plain.Length; i++)
            output[i] = encode[plain[i]];
        return output;
    }

    public static byte[] Decrypt(ReadOnlySpan<byte> cipher)
    {
        var decode = Tables.Value.Decode;
        var output = new byte[cipher.Length];
        for (var i = 0; i < cipher.Length; i++)
            output[i] = decode[cipher[i]];
        return output;
    }
}

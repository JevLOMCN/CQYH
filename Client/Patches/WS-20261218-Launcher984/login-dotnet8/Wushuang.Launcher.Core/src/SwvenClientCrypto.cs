namespace Wushuang.Launcher.Core;

/// <summary>
/// 永恒传奇 swven：6×256 多表置换，Config INI 按文件名选 bucket（与 Mir3DCrypto 一致）。
/// </summary>
public static class SwvenClientCrypto
{
    private const string IpIniHint = "IP.ini";

    public static bool IsSwvenClient(string clientRoot)
    {
        if (string.IsNullOrWhiteSpace(clientRoot) || !Directory.Exists(clientRoot))
            return false;

        var mirRc = Path.Combine(clientRoot, "Binaries", "Win64", "MirRC.dll");
        var configPak = Path.Combine(clientRoot, "MMOGame", "Config", "00000.pak");
        return File.Exists(mirRc) && File.Exists(configPak);
    }

    public static int BucketForFileName(string fileNameOrPath)
    {
        var name = Path.GetFileName(fileNameOrPath.Replace('/', '\\'));
        var sum = 0;
        foreach (var ch in name.ToLowerInvariant())
            sum += ch;
        return sum % 5;
    }

    public static bool TryLoadTables(string clientRoot, out byte[][] encodeTables, Action<string>? log = null)
    {
        encodeTables = [];
        foreach (var path in EnumerateKeyPaths(clientRoot))
        {
            if (!File.Exists(path))
                continue;
            try
            {
                var blob = File.ReadAllBytes(path);
                if (TryParseMultiTables(blob, out encodeTables))
                {
                    log?.Invoke($"已加载 swven 密钥：{path}");
                    return true;
                }
            }
            catch
            {
                /* try next */
            }
        }

        log?.Invoke("未找到有效的 swven_multi_tables.bin（1536 字节）。");
        return false;
    }

    public static byte[] EncryptIpIni(ReadOnlySpan<byte> plain, byte[] encodeTable)
    {
        var output = new byte[plain.Length];
        for (var i = 0; i < plain.Length; i++)
            output[i] = encodeTable[plain[i]];
        return output;
    }

    public static byte[] EncryptIpIniForClient(string clientRoot, ReadOnlySpan<byte> plain, Action<string>? log = null)
    {
        if (!TryLoadTables(clientRoot, out var encodeTables, log))
            throw new FileNotFoundException(
                "swven 客户端需要 keys\\swven_multi_tables.bin。可放在客户端根目录\\keys\\ 或 C:\\CQYH\\Tools\\swven_keys\\。");

        var bucket = BucketForFileName(IpIniHint);
        return EncryptIpIni(plain, encodeTables[bucket]);
    }

    private static IEnumerable<string> EnumerateKeyPaths(string clientRoot)
    {
        if (!string.IsNullOrWhiteSpace(clientRoot))
            yield return Path.Combine(clientRoot, "keys", "swven_multi_tables.bin");

        foreach (var baseDir in new[] { AppContext.BaseDirectory, Environment.ProcessPath is { } p ? Path.GetDirectoryName(p) : null })
        {
            if (string.IsNullOrWhiteSpace(baseDir))
                continue;
            for (var dir = baseDir; !string.IsNullOrEmpty(dir); dir = Path.GetDirectoryName(dir)!)
            {
                yield return Path.Combine(dir, "keys", "swven_multi_tables.bin");
            }
        }

        yield return @"C:\CQYH\Tools\swven_keys\swven_multi_tables.bin";
        yield return @"C:\CQYH\ConfigCryptoTool\keys\swven_multi_tables.bin";
    }

    private static bool TryParseMultiTables(byte[] blob, out byte[][] encodeTables)
    {
        encodeTables = [];
        if (blob.Length != 1536)
            return false;

        encodeTables = new byte[5][];
        for (var i = 0; i < 5; i++)
        {
            var decode = blob.AsSpan(i * 256, 256).ToArray();
            if (!IsPermutation(decode))
                return false;
            encodeTables[i] = Invert(decode);
        }

        var pakDecode = blob.AsSpan(5 * 256, 256).ToArray();
        return IsPermutation(pakDecode);
    }

    private static bool IsPermutation(byte[] table)
    {
        if (table.Length != 256)
            return false;
        var seen = new bool[256];
        foreach (var b in table)
        {
            if (seen[b])
                return false;
            seen[b] = true;
        }

        return true;
    }

    private static byte[] Invert(byte[] decode)
    {
        var encode = new byte[256];
        for (var i = 0; i < 256; i++)
            encode[decode[i]] = (byte)i;
        return encode;
    }
}
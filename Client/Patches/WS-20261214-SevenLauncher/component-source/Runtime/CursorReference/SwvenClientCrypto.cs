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
        if (!TryParseMultiTables(BundledSwvenTables.Load(), out encodeTables))
            throw new InvalidDataException("内置资源支持数据校验失败。");
        return true;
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
                "内置资源支持数据缺失。");

        var bucket = BucketForFileName(IpIniHint);
        return EncryptIpIni(plain, encodeTables[bucket]);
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
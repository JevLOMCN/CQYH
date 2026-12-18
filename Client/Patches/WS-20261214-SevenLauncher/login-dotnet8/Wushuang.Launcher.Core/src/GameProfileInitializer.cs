using System.Reflection;
using System.Text;
using System.Text.RegularExpressions;

namespace Wushuang.Launcher.Core;

public static class GameProfileInitializer
{
    private const string ResourcePrefix = "Wushuang.Launcher.ClientProfile.";
    private const long DecoderOffset = 42_237_440L;
    private static readonly Assembly Asm = typeof(GameProfileInitializer).Assembly;
    private static readonly byte[] Decoder = LoadResource("decoder.bin");
    private static readonly string[] ProfileNames = Asm.GetManifestResourceNames()
        .Where(static n => n.StartsWith(ResourcePrefix, StringComparison.Ordinal)
                           && (n.EndsWith(".ini", StringComparison.Ordinal) || n.EndsWith(".enc", StringComparison.Ordinal)))
        .Select(static n => n[ResourcePrefix.Length..])
        .Order(StringComparer.Ordinal)
        .ToArray();

    public static bool IsPairedClient(string clientRoot)
    {
        try
        {
            var rel = LauncherSettings.ResolveGameRelativePath(clientRoot);
            if (rel is null)
                return false;

            using var fs = File.OpenRead(Path.Combine(clientRoot, rel));
            if (fs.Length < DecoderOffset + Decoder.Length)
                return false;

            fs.Position = DecoderOffset;
            var stamp = new byte[Decoder.Length];
            fs.ReadExactly(stamp);
            return stamp.AsSpan().SequenceEqual(Decoder);
        }
        catch
        {
            return false;
        }
    }

    public static int EnsureForClient(string clientRoot, string documentsGameFolder, bool gameRunning, Action<string>? log)
    {
        LauncherSettings.ValidateDocumentsGameFolder(documentsGameFolder);
        documentsGameFolder = documentsGameFolder.Trim();

        if (!IsPairedClient(clientRoot))
            throw new InvalidDataException("客户端配置格式不匹配，请使用配套客户端。");

        var docs = Environment.GetFolderPath(Environment.SpecialFolder.Personal);
        if (string.IsNullOrEmpty(docs))
            throw new IOException("无法定位当前用户的文档目录。");

        return EnsureDirectory(
            Path.Combine(docs, "My Games", documentsGameFolder, "MMOGame", "Config"),
            documentsGameFolder,
            gameRunning,
            log);
    }

    public static int EnsureDirectory(
        string directory,
        string documentsGameFolder,
        bool gameRunning = false,
        Action<string>? log = null)
    {
        LauncherSettings.ValidateDocumentsGameFolder(documentsGameFolder);
        documentsGameFolder = documentsGameFolder.Trim();
        directory = Path.GetFullPath(directory);

        using var mutex = new Mutex(false, @"Local\Wushuang.Launcher.ProfileInit");
        bool acquired;
        try { acquired = mutex.WaitOne(0); }
        catch (AbandonedMutexException) { acquired = true; }
        if (!acquired)
            throw new IOException("另一个登录器正在检查游戏本地配置，请稍后重试。");

        try
        {
            if (ProfileNames.Length != 20 || Decoder.Length != 65536)
                throw new InvalidDataException("登录器内置配置不完整，请重新获取登录器。");

            var pending = new List<(string Name, byte[] Data)>();
            foreach (var name in ProfileNames)
            {
                var data = PrepareProfileBytes(name, documentsGameFolder);
                if (!IsValid(name, data, documentsGameFolder))
                    throw new InvalidDataException("登录器内置游戏配置校验失败。");

                var path = Path.Combine(directory, name);
                if (!File.Exists(path) || new FileInfo(path).Length > 8_388_608
                    || !IsValid(name, File.ReadAllBytes(path), documentsGameFolder))
                    pending.Add((name, data));
            }

            if (pending.Count == 0)
                return 0;

            if (gameRunning)
                throw new IOException("本地配置需要修复，请先退出已运行的游戏，再点击开始游戏。");

            Directory.CreateDirectory(directory);
            var backupRoot = Path.Combine(
                Path.GetDirectoryName(directory)!,
                "ConfigBackups",
                DateTime.Now.ToString("yyyyMMdd-HHmmss") + "-" + Guid.NewGuid().ToString("N"));

            foreach (var (name, data) in pending)
            {
                var target = Path.Combine(directory, name);
                if (File.Exists(target))
                {
                    Directory.CreateDirectory(backupRoot);
                    File.Copy(target, Path.Combine(backupRoot, name));
                }

                var tmp = target + "." + Guid.NewGuid().ToString("N") + ".tmp";
                try
                {
                    File.WriteAllBytes(tmp, data);
                    File.Move(tmp, target, overwrite: true);
                }
                finally
                {
                    if (File.Exists(tmp))
                        File.Delete(tmp);
                }
            }

            log?.Invoke($"已初始化或修复 {pending.Count} 个游戏本地配置文件（{documentsGameFolder}）。");
            return pending.Count;
        }
        finally
        {
            mutex.ReleaseMutex();
        }
    }

    public static bool IsValid(string name, byte[] data, string documentsGameFolder)
    {
        if (name == "config.enc")
            return data.Length == 256 && data.Distinct().Count() == 256;

        if (data.Length is < 8 or > 8_388_608)
            return false;

        if (!TryDecode(data, out var text))
            return false;

        var lines = text.Split('\n')
            .Select(static l => l.Trim())
            .Where(static l => l.Length > 0 && !l.StartsWith(';') && !l.StartsWith('#'))
            .ToArray();

        if (!lines.Any(static l => Regex.IsMatch(l, @"^\[[\w. ]+\]$")))
            return false;
        if (text.Count(static c => char.IsControl(c) && c is not ('\r' or '\n' or '\t')) > text.Length / 100)
            return false;

        if (name != "MMOEngine.ini")
            return true;

        var expected = "MyDocumentsSubDirName=" + documentsGameFolder.Trim();
        var inCore = false;
        var hasCooked = false;
        var hasExt = false;
        foreach (var line in lines)
        {
            if (line.StartsWith('['))
            {
                inCore = line.Equals("[Core.System]", StringComparison.OrdinalIgnoreCase);
                continue;
            }

            if (!inCore)
                continue;

            var body = line.TrimStart('+', '.');
            if ((body.StartsWith("Paths=", StringComparison.OrdinalIgnoreCase)
                 || body.StartsWith("SeekFreePCPaths=", StringComparison.OrdinalIgnoreCase))
                && body.Contains("CookedPC", StringComparison.OrdinalIgnoreCase))
            {
                hasCooked = true;
            }

            if (body.Equals("Extensions=u", StringComparison.OrdinalIgnoreCase))
                hasExt = true;
        }

        return hasCooked && hasExt
               && lines.Any(l => l.Equals(expected, StringComparison.OrdinalIgnoreCase));
    }

    private static byte[] PrepareProfileBytes(string name, string documentsGameFolder)
    {
        var raw = LoadResource(name);
        if (name != "MMOEngine.ini")
            return raw;

        if (!TryDecode(raw, out var text, out var unicode))
            throw new InvalidDataException("无法解码内置 MMOEngine.ini。");

        var patched = Regex.Replace(
            text,
            @"^(\s*MyDocumentsSubDirName\s*=\s*).+$",
            m => m.Groups[1].Value + documentsGameFolder.Trim(),
            RegexOptions.Multiline | RegexOptions.IgnoreCase);

        if (patched.IndexOf("MyDocumentsSubDirName=" + documentsGameFolder.Trim(), StringComparison.OrdinalIgnoreCase) < 0)
            throw new InvalidDataException("内置 MMOEngine.ini 缺少 MyDocumentsSubDirName。");

        var decoded = unicode
            ? Encoding.Unicode.GetPreamble().Concat(Encoding.Unicode.GetBytes(patched)).ToArray()
            : Encoding.UTF8.GetBytes(patched);
        return Encode(decoded);
    }

    private static bool TryDecode(byte[] data, out string text) => TryDecode(data, out text, out _);

    private static bool TryDecode(byte[] data, out string text, out bool unicode)
    {
        text = "";
        unicode = false;
        try
        {
            var decoded = new byte[data.Length];
            for (var i = 0; i < data.Length; i++)
                decoded[i] = Decoder[data[i] * 256 + (i & 0xFF)];

            unicode = decoded.Length >= 2 && decoded[0] == 0xFF && decoded[1] == 0xFE;
            text = unicode
                ? Encoding.Unicode.GetString(decoded, 2, decoded.Length - 2)
                : Encoding.UTF8.GetString(decoded);
            return true;
        }
        catch
        {
            return false;
        }
    }

    private static byte[] Encode(byte[] decoded)
    {
        var encoded = new byte[decoded.Length];
        for (var i = 0; i < decoded.Length; i++)
        {
            var slot = i & 0xFF;
            var want = decoded[i];
            var found = -1;
            for (var b = 0; b < 256; b++)
            {
                if (Decoder[b * 256 + slot] == want)
                {
                    found = b;
                    break;
                }
            }

            if (found < 0)
                throw new InvalidDataException("无法重新编码游戏配置。");
            encoded[i] = (byte)found;
        }

        return encoded;
    }

    private static byte[] LoadResource(string name)
    {
        using var stream = Asm.GetManifestResourceStream(ResourcePrefix + name)
                           ?? throw new InvalidDataException("登录器缺少内置配置资源。");
        using var ms = new MemoryStream();
        stream.CopyTo(ms);
        return ms.ToArray();
    }
}

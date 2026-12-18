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

    public static int EnsureForClient(string clientRoot, string documentsGameFolder, bool gameRunning, Action<string>? log)
    {
        LauncherSettings.ValidateDocumentsGameFolder(documentsGameFolder);
        documentsGameFolder = documentsGameFolder.Trim();

        using var fs = File.OpenRead(Path.Combine(clientRoot, LauncherSettings.GameRelativePath));
        if (fs.Length < DecoderOffset + Decoder.Length)
            throw new InvalidDataException("客户端配置格式不匹配，请使用配套客户端。");

        fs.Position = DecoderOffset;
        var stamp = new byte[Decoder.Length];
        fs.ReadExactly(stamp);
        if (!stamp.AsSpan().SequenceEqual(Decoder))
            throw new InvalidDataException("客户端配置格式不匹配，请更新配套登录器。");

        var defaults = Path.Combine(clientRoot, "MMOGame", "Config", "DefaultEngine.ini");
        if (File.Exists(defaults))
            SynchronizeClientDocumentsDirectory(defaults, documentsGameFolder, gameRunning);

        var gameDefaults = Path.Combine(clientRoot, "MMOGame", "Config", "DefaultGame.ini");
        if (File.Exists(gameDefaults)) SynchronizeSevenProfessionConfig(gameDefaults, gameRunning);

        var docs = Environment.GetFolderPath(Environment.SpecialFolder.Personal);
        if (string.IsNullOrEmpty(docs))
            throw new IOException("无法定位当前用户的文档目录。");

        return EnsureDirectory(
            Path.Combine(docs, "My Games", documentsGameFolder, "MMOGame", "Config"),
            documentsGameFolder,
            gameRunning,
            log);
    }

    // Shipping selects its user-config directory from the installed DefaultEngine.ini.
    // A launcher's compile-time folder can belong to another client distribution.
    public static string ResolveDocumentsGameFolderFromDefaultEngine(byte[] encrypted, string fallback)
    {
        var decoded = new byte[encrypted.Length];
        for (var i = 0; i < encrypted.Length; i++)
            decoded[i] = Decoder[encrypted[i] * 256 + (i & 0xFF)];
        return ResolveDocumentsGameFolderFromPlaintext(decoded, fallback);
    }

    public static string ResolveDocumentsGameFolderFromPlaintext(byte[] decoded, string fallback)
    {
        LauncherSettings.ValidateDocumentsGameFolder(fallback);
        string text;
        if (decoded.AsSpan().StartsWith(new byte[] { 0xff, 0xfe }))
            text = Encoding.Unicode.GetString(decoded, 2, decoded.Length - 2);
        else if (decoded.AsSpan().StartsWith(new byte[] { 0xfe, 0xff }))
            text = Encoding.BigEndianUnicode.GetString(decoded, 2, decoded.Length - 2);
        else
        {
            var offset = decoded.AsSpan().StartsWith(new byte[] { 0xef, 0xbb, 0xbf }) ? 3 : 0;
            text = new UTF8Encoding(false, true).GetString(decoded, offset, decoded.Length - offset);
        }
        var inStandardUser = false;
        foreach (var sourceLine in text.Split('\n'))
        {
            var line = sourceLine.Trim();
            if (line.StartsWith(';') || line.StartsWith('#') || line.Length == 0) continue;
            if (line.StartsWith('['))
            {
                inStandardUser = line.Equals("[Windows.StandardUser]", StringComparison.OrdinalIgnoreCase);
                continue;
            }
            if (!inStandardUser) continue;
            var eq = line.IndexOf('=');
            if (eq <= 0 || !line[..eq].Trim().Equals("MyDocumentsSubDirName", StringComparison.OrdinalIgnoreCase)) continue;
            var folder = line[(eq + 1)..].Trim();
            if (folder.Length >= 2 && folder[0] == '"' && folder[^1] == '"') folder = folder[1..^1];
            LauncherSettings.ValidateDocumentsGameFolder(folder);
            return folder;
        }
        return fallback.Trim();
    }

    public static byte[] PatchDefaultEngineDocumentsDirectory(byte[] encrypted, string desiredFolder)
    {
        LauncherSettings.ValidateDocumentsGameFolder(desiredFolder);
        desiredFolder = desiredFolder.Trim();
        var decoded = new byte[encrypted.Length];
        for (var i = 0; i < encrypted.Length; i++)
            decoded[i] = Decoder[encrypted[i] * 256 + (i & 0xFF)];
        Encoding encoding;
        var bom = 0;
        if (decoded.AsSpan().StartsWith(new byte[] { 0xff, 0xfe })) { encoding = Encoding.Unicode; bom = 2; }
        else if (decoded.AsSpan().StartsWith(new byte[] { 0xfe, 0xff })) { encoding = Encoding.BigEndianUnicode; bom = 2; }
        else { encoding = new UTF8Encoding(false, true); if (decoded.AsSpan().StartsWith(new byte[] { 0xef, 0xbb, 0xbf })) bom = 3; }
        var text = encoding.GetString(decoded, bom, decoded.Length - bom);
        var headers = Regex.Matches(text, @"(?im)^[ \t]*\[[^\r\n]+\][ \t]*\r?$");
        Match? header = null; var sectionEnd = text.Length;
        for (var i = 0; i < headers.Count; i++)
            if (headers[i].Value.Trim().Equals("[Windows.StandardUser]", StringComparison.OrdinalIgnoreCase))
            { header = headers[i]; if (i + 1 < headers.Count) sectionEnd = headers[i + 1].Index; break; }
        if (header is null) throw new InvalidDataException("客户端 DefaultEngine.ini 缺少 Windows.StandardUser 配置。");
        var sectionStart = header.Index + header.Length;
        var section = text[sectionStart..sectionEnd];
        var fields = Regex.Matches(section, @"(?im)^([ \t]*MyDocumentsSubDirName[ \t]*=[ \t]*)([^\r\n]*)");
        if (fields.Count != 1) throw new InvalidDataException("客户端文档目录配置缺失或重复。");
        var value = fields[0].Groups[2]; var original = value.Value; var stripped = original.TrimEnd();
        var formatted = stripped.Length >= 2 && stripped[0] == '"' && stripped[^1] == '"' ? "\"" + desiredFolder + "\"" : desiredFolder;
        var replacement = formatted + original[stripped.Length..];
        var absolute = sectionStart + value.Index;
        var patched = text[..absolute] + replacement + text[(absolute + value.Length)..];
        var body = encoding.GetBytes(patched); var plain = decoded.AsSpan(0, bom).ToArray().Concat(body).ToArray();
        var result = Encode(plain);
        if (ResolveDocumentsGameFolderFromDefaultEngine(result, desiredFolder) != desiredFolder)
            throw new InvalidDataException("客户端文档目录回读校验失败。");
        return result;
    }

    public static bool SynchronizeClientDocumentsDirectory(string defaultEnginePath, string desiredFolder, bool gameRunning)
    {
        var original = File.ReadAllBytes(defaultEnginePath);
        var patched = PatchDefaultEngineDocumentsDirectory(original, desiredFolder);
        if (original.AsSpan().SequenceEqual(patched)) return false;
        if (gameRunning) throw new IOException("客户端文档目录需要同步，请先退出已运行的游戏。");
        WriteAtomically(defaultEnginePath, patched);
        return true;
    }

    public static byte[] RepairSevenProfessionGameProfile(byte[] encrypted)
    {
        var decoded = new byte[encrypted.Length];
        for (var i = 0; i < encrypted.Length; i++) decoded[i] = Decoder[encrypted[i] * 256 + (i & 0xFF)];
        Encoding encoding; var bom = 0;
        if (decoded.AsSpan().StartsWith(new byte[] { 0xff, 0xfe })) { encoding = Encoding.Unicode; bom = 2; }
        else if (decoded.AsSpan().StartsWith(new byte[] { 0xfe, 0xff })) { encoding = Encoding.BigEndianUnicode; bom = 2; }
        else { encoding = new UTF8Encoding(false, true); if (decoded.AsSpan().StartsWith(new byte[] { 0xef, 0xbb, 0xbf })) bom = 3; }
        var text = encoding.GetString(decoded, bom, decoded.Length - bom);
        var patched = SevenProfessionProfile.RepairText(text);
        if (patched == text) return encrypted;
        return Encode(decoded.AsSpan(0, bom).ToArray().Concat(encoding.GetBytes(patched)).ToArray());
    }

    public static bool SynchronizeSevenProfessionConfig(string path, bool gameRunning)
    {
        var original = File.ReadAllBytes(path); var patched = RepairSevenProfessionGameProfile(original);
        if (original.AsSpan().SequenceEqual(patched)) return false;
        if (gameRunning) throw new IOException("职业界面配置需要同步，请先退出已运行的游戏。");
        WriteAtomically(path, patched); return true;
    }

    private static void WriteAtomically(string target, byte[] data)
    {
        var attrs = File.Exists(target) ? File.GetAttributes(target) : FileAttributes.Normal;
        var readOnly = (attrs & FileAttributes.ReadOnly) != 0;
        var temporary = target + "." + Guid.NewGuid().ToString("N") + ".tmp";
        try
        {
            File.WriteAllBytes(temporary, data);
            if (readOnly) File.SetAttributes(target, attrs & ~FileAttributes.ReadOnly);
            File.Move(temporary, target, overwrite: true);
        }
        finally
        {
            if (readOnly && File.Exists(target)) File.SetAttributes(target, attrs);
            if (File.Exists(temporary)) File.Delete(temporary);
        }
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
                var existing = File.Exists(path) && new FileInfo(path).Length <= 8_388_608 ? File.ReadAllBytes(path) : null;
                if (name == "MMOGame.ini" && existing is not null && TryDecode(existing, out var gameText)
                    && Regex.IsMatch(gameText, @"(?im)^[ \t]*\[ProfessionalConfig\][ \t]*\r?$"))
                {
                    var repaired = RepairSevenProfessionGameProfile(existing);
                    if (!repaired.AsSpan().SequenceEqual(existing)) pending.Add((name, repaired));
                    continue;
                }
                if (existing is null || !IsValid(name, existing, documentsGameFolder)) pending.Add((name, data));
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

                WriteAtomically(target, data);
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

        if (name == "MMOGame.ini")
        {
            try { return SevenProfessionProfile.RepairText(text) == text; }
            catch (InvalidDataException) { return false; }
        }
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
        if (name == "MMOGame.ini") return RepairSevenProfessionGameProfile(raw);
        if (name != "MMOEngine.ini")
            return raw;

        if (!TryDecode(raw, out var text, out var unicode))
            throw new InvalidDataException("无法解码内置 MMOEngine.ini。");

        var patched = Regex.Replace(
            text,
            @"^([ \t]*MyDocumentsSubDirName[ \t]*=[ \t]*)[^\r\n]*",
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
                : decoded.Length >= 2 && decoded[0] == 0xFE && decoded[1] == 0xFF
                    ? Encoding.BigEndianUnicode.GetString(decoded, 2, decoded.Length - 2)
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

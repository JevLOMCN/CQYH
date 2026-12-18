using System.ComponentModel;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Security.Cryptography;

namespace Wushuang.Launcher.Core;

/// <summary>swven MPQ PAK only. Native library and substitution tables stay inside the launcher.</summary>
public sealed class SwvenPakArchive : IDisposable
{
    private const string Library = "CQYHStormLib";
    public const int MaxEntryBytes = 512 * 1024 * 1024;
    private IntPtr handle;
    private readonly bool writable;
    private static readonly Lazy<byte[]> Tables = new(() =>
    {
        using var s = typeof(SwvenPakArchive).Assembly.GetManifestResourceStream("Swven.ResourceTables")
            ?? throw new InvalidDataException("缺少内置资源密钥。");
        using var m = new MemoryStream(); s.CopyTo(m); var bytes = m.ToArray();
        if (bytes.Length != 1536 || Enumerable.Range(0, 6).Any(t => bytes.Skip(t * 256).Take(256).Distinct().Count() != 256))
            throw new InvalidDataException("内置资源密钥无效。");
        return bytes;
    });
    static SwvenPakArchive()
    {
        NativeLibrary.SetDllImportResolver(typeof(SwvenPakArchive).Assembly, (name, assembly, path) =>
        {
            if (name != Library) return IntPtr.Zero;
            using var s = assembly.GetManifestResourceStream("Swven.StormLib") ?? throw new InvalidDataException("缺少内置 PAK 组件。");
            using var m = new MemoryStream(); s.CopyTo(m); var bytes = m.ToArray();
            var sha = Convert.ToHexString(SHA256.HashData(bytes));
            var folder = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "CQYHLauncher", "PakNative", sha);
            Directory.CreateDirectory(folder); var target = Path.Combine(folder, "StormLib.dll");
            if (!File.Exists(target) || !SHA256.HashData(File.ReadAllBytes(target)).AsSpan().SequenceEqual(SHA256.HashData(bytes)))
            {
                var tmp = target + "." + Guid.NewGuid().ToString("N"); File.WriteAllBytes(tmp, bytes);
                try { File.Move(tmp, target, true); } finally { if (File.Exists(tmp)) File.Delete(tmp); }
            }
            return NativeLibrary.Load(target);
        });
    }
    public SwvenPakArchive(string path, bool write = false)
    {
        writable = write;
        if (!SFileOpenArchive(path, 2, write ? 0u : 0x100u, out handle)) throw Error("打开 PAK 失败");
    }
    public static string EntryName(string name)
    {
        name = name.Replace('/', '\\');
        if (name.Length is 0 or > 240 || name.Any(c => char.IsControl(c) || c is ':' or '*' or '?' or '"' or '<' or '>' or '|')
            || name.Split('\\').Any(p => p.Length == 0 || p is "." or ".." || p.TrimEnd(' ', '.') != p || p.StartsWith('(')))
            throw new InvalidDataException("PAK 包内路径无效，不能写入内部索引或越级路径。");
        return name;
    }
    public byte[]? Read(string name)
    {
        ObjectDisposedException.ThrowIf(handle == IntPtr.Zero, this);
        if (!SFileOpenFileEx(handle, name, 0, out var file))
        {
            if (Marshal.GetLastWin32Error() == 2) return null;
            throw Error("读取 PAK 条目失败：" + name);
        }
        try
        {
            uint high = 0; uint size = SFileGetFileSize(file, ref high);
            if (high != 0 || size > MaxEntryBytes) throw new InvalidDataException("单个 PAK 条目超过 512 MB。");
            var bytes = new byte[(int)size];
            if (size != 0 && (!SFileReadFile(file, bytes, size, out var read, IntPtr.Zero) || read != size)) throw Error("PAK 条目读取不完整");
            return bytes;
        }
        finally { SFileCloseFile(file); }
    }
    public void Put(string name, byte[] bytes)
    {
        ObjectDisposedException.ThrowIf(handle == IntPtr.Zero, this);
        if (!writable) throw new InvalidOperationException("PAK 为只读。");
        name = EntryName(name);
        if (bytes.Length > MaxEntryBytes) throw new InvalidDataException("单个 PAK 条目超过 512 MB。");
        var tmp = Path.Combine(Path.GetTempPath(), "cqyh-pak-" + Guid.NewGuid().ToString("N") + ".tmp");
        try
        {
            File.WriteAllBytes(tmp, bytes);
            // MPQ_FILE_REPLACEEXISTING | MPQ_FILE_COMPRESS. Do not remove the old entry before add succeeds.
            if (!SFileAddFile(handle, tmp, name, 0x80000200u)) throw Error("写入 PAK 条目失败：" + name);
            if (!SFileFlushArchive(handle)) throw Error("保存 PAK 失败");
        }
        finally { File.Delete(tmp); }
    }
    public static byte[] Transform(byte[] bytes, string name, bool encode)
    {
        var ext = Path.GetExtension(name).ToLowerInvariant();
        int bucket = ext is ".txt" or ".ini" ? EntryName(name).Split('\\')[^1].ToLowerInvariant().Sum(c => (int)c) % 5 : 5;
        var table = Tables.Value; var map = new byte[256];
        for (int i = 0; i < 256; i++) { if (encode) map[table[bucket * 256 + i]] = (byte)i; else map[i] = table[bucket * 256 + i]; }
        var output = new byte[bytes.Length]; for (int i = 0; i < bytes.Length; i++) output[i] = map[bytes[i]];
        return output;
    }
    public string? MemberMd5(string name, bool plain)
    {
        var bytes = Read(EntryName(name)); if (bytes is null) return null;
        return Convert.ToHexString(MD5.HashData(plain ? Transform(bytes, name, false) : bytes));
    }
    private static Exception Error(string message) => new IOException(message, new Win32Exception(Marshal.GetLastWin32Error()));
    public void Dispose() { if (handle != IntPtr.Zero) { SFileCloseArchive(handle); handle = IntPtr.Zero; } }
    [DllImport(Library, CharSet = CharSet.Ansi, ExactSpelling = true, SetLastError = true)] [return: MarshalAs(UnmanagedType.I1)] private static extern bool SFileOpenArchive([MarshalAs(UnmanagedType.LPTStr)] string path, uint priority, uint flags, out IntPtr archive);
    [DllImport(Library, CharSet = CharSet.Ansi, ExactSpelling = true, SetLastError = true)] [return: MarshalAs(UnmanagedType.I1)] private static extern bool SFileOpenFileEx(IntPtr archive, string name, uint scope, out IntPtr file);
    [DllImport(Library, ExactSpelling = true, SetLastError = true)] private static extern uint SFileGetFileSize(IntPtr file, ref uint high);
    [DllImport(Library, ExactSpelling = true, SetLastError = true)] [return: MarshalAs(UnmanagedType.I1)] private static extern bool SFileReadFile(IntPtr file, [Out] byte[] bytes, uint size, out uint read, IntPtr overlapped);
    [DllImport(Library, CharSet = CharSet.Ansi, ExactSpelling = true, SetLastError = true)] [return: MarshalAs(UnmanagedType.I1)] private static extern bool SFileAddFile(IntPtr archive, [MarshalAs(UnmanagedType.LPTStr)] string source, string name, uint flags);
    [DllImport(Library, ExactSpelling = true, SetLastError = true)] [return: MarshalAs(UnmanagedType.I1)] private static extern bool SFileFlushArchive(IntPtr archive);
    [DllImport(Library, ExactSpelling = true)] [return: MarshalAs(UnmanagedType.I1)] private static extern bool SFileCloseFile(IntPtr file);
    [DllImport(Library, ExactSpelling = true)] [return: MarshalAs(UnmanagedType.I1)] private static extern bool SFileCloseArchive(IntPtr archive);
}

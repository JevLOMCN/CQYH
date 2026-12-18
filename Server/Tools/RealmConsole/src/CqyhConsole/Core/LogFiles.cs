using System.Text;

namespace CqyhConsole.Core;

/// <summary>Locates and tails server logs with shared read access, so running servers keep writing.</summary>
public static class LogFiles
{
    public static IEnumerable<string> FindAll(ConsoleSettings settings, ServiceDef def, int pid)
    {
        var root = Path.Combine(settings.Bin, def.LogDir);
        if (!Directory.Exists(root)) return Array.Empty<string>();
        return Directory.GetDirectories(root).OrderByDescending(d => d, StringComparer.Ordinal)
            .SelectMany(day => Directory.GetFiles(day, def.LogPrefix + "_" + pid + "_*.log"));
    }
    static readonly Encoding StrictUtf8 = new UTF8Encoding(false, true);
    static Encoding Gbk => Encoding.GetEncoding(936);

    public static string? Find(ConsoleSettings settings, ServiceDef def, int pid)
    {
        var root = Path.Combine(settings.Bin, def.LogDir);
        if (!Directory.Exists(root)) return null;
        var pattern = def.LogPrefix + "_" + pid + "_*.log";
        foreach (var day in Directory.GetDirectories(root).OrderByDescending(d => d, StringComparer.Ordinal).Take(3))
        {
            var hit = Directory.GetFiles(day, pattern).OrderByDescending(File.GetLastWriteTimeUtc).FirstOrDefault();
            if (hit != null) return hit;
        }
        return null;
    }

    public static string ReadTail(string path, int maxBytes)
    {
        using var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);
        long start = Math.Max(0, stream.Length - maxBytes);
        stream.Seek(start, SeekOrigin.Begin);
        var buffer = new byte[stream.Length - start];
        int read = 0;
        while (read < buffer.Length)
        {
            int n = stream.Read(buffer, read, buffer.Length - read);
            if (n == 0) break;
            read += n;
        }
        int offset = 0;
        if (start > 0)
        {
            int nl = Array.IndexOf(buffer, (byte)'\n', 0, read);
            offset = nl >= 0 ? nl + 1 : 0;
        }
        return Decode(buffer, offset, read - offset);
    }

    public static string Decode(byte[] bytes, int offset, int count)
    {
        if (count >= 3 && bytes[offset] == 0xEF && bytes[offset + 1] == 0xBB && bytes[offset + 2] == 0xBF)
            return Encoding.UTF8.GetString(bytes, offset + 3, count - 3);
        try { return StrictUtf8.GetString(bytes, offset, count); }
        catch (DecoderFallbackException) { return Gbk.GetString(bytes, offset, count); }
    }

    public static string LastLine(string path)
    {
        try
        {
            var text = ReadTail(path, 8192);
            var lines = text.Split('\n');
            for (int i = lines.Length - 1; i >= 0; i--)
            {
                var line = lines[i].TrimEnd('\r').Trim();
                if (line.Length > 0) return line.Length > 160 ? line[..160] + "…" : line;
            }
            return "（日志为空，可能还在缓冲）";
        }
        catch (IOException ex) { return "读取日志失败：" + ex.Message; }
        catch (UnauthorizedAccessException) { return "没有权限读取日志"; }
    }

    /// <summary>Search the whole current-process log, including startup markers outside the tail.</summary>
    public static bool ContainsSince(string path, string marker, double sinceUnix)
    {
        try
        {
            var info = new FileInfo(path);
            if (!info.Exists) return false;
            var modified = new DateTimeOffset(info.LastWriteTimeUtc).ToUnixTimeMilliseconds() / 1000.0;
            if (modified < sinceUnix) return false;
            using var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);
            var needle = Encoding.ASCII.GetBytes(marker);
            if (needle.Length == 0) return true;
            var buffer = new byte[64 * 1024 + needle.Length];
            int carry = 0, read;
            while ((read = stream.Read(buffer, carry, 64 * 1024)) > 0)
            {
                int count = carry + read;
                if (buffer.AsSpan(0, count).IndexOf(needle) >= 0) return true;
                carry = Math.Min(needle.Length - 1, count);
                buffer.AsSpan(count - carry, carry).CopyTo(buffer);
            }
            return false;
        }
        catch (IOException) { return false; }
        catch (UnauthorizedAccessException) { return false; }
    }
}

/// <summary>Readiness belongs to one verified process lifetime, not the latest log tail.</summary>
public sealed class GameReadyTracker
{
    string? identity;
    bool ready;

    public bool Check(string processIdentity, IEnumerable<string> logs, double sinceUnix)
    {
        if (identity != processIdentity)
        {
            identity = processIdentity;
            ready = false;
        }
        if (!ready)
            ready = logs.Any(path => LogFiles.ContainsSince(path, "all servers are ready", sinceUnix));
        return ready;
    }
}

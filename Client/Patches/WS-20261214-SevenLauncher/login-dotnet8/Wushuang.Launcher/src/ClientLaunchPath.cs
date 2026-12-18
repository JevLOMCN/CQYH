using System;
using System.ComponentModel;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Threading;
using System.Threading.Tasks;

namespace Wushuang.Launcher;

// Compatibility for older game file APIs. Only the session path changes.
// The installation, backups, update transactions and visible logs keep their real paths.
internal static class ClientLaunchPath
{
    [DllImport("kernel32.dll", EntryPoint = "GetShortPathNameW", ExactSpelling = true, CharSet = CharSet.Unicode)]
    private static extern uint GetShortPathName(string path, StringBuilder result, uint length);

    private static bool Simple(string path) => path.All(c => c > ' ' && c < 127);
    private static string Normalize(string path) => Path.TrimEndingDirectorySeparator(Path.GetFullPath(path));

    private static string? Short(string path)
    {
        var buffer = new StringBuilder(32768);
        var count = GetShortPathName(path, buffer, (uint)buffer.Capacity);
        if (count == 0 || count >= buffer.Capacity) return null;
        var candidate = buffer.ToString();
        return Simple(candidate) && Directory.Exists(candidate) ? candidate : null;
    }

    private static bool PointsTo(string alias, string original)
    {
        var dir = new DirectoryInfo(alias);
        if (!dir.Exists || !dir.Attributes.HasFlag(FileAttributes.ReparsePoint)) return false;
        var target = dir.ResolveLinkTarget(false);
        return target != null && Normalize(target.FullName).Equals(original, StringComparison.Ordinal);
    }

    internal static async Task<string?> JunctionAsync(string original, string local, CancellationToken ct)
    {
        if (original.StartsWith(@"\\", StringComparison.Ordinal)) return null;
        if (string.IsNullOrEmpty(local) || !Path.IsPathFullyQualified(local)) return null;
        var parent = Path.Combine(local, "CQYHLauncher", "ClientPaths");
        if (parent.StartsWith(original + Path.DirectorySeparatorChar, StringComparison.OrdinalIgnoreCase)) return null;
        Directory.CreateDirectory(parent);
        if (File.GetAttributes(parent).HasFlag(FileAttributes.ReparsePoint)) return null;
        var baseDir = Simple(parent) ? parent : Short(parent);
        if (baseDir == null) return null;
        var name = Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(original)))[..24];
        var alias = Path.Combine(baseDir, name);
        if (PointsTo(alias,original)) return alias;
        if (Directory.Exists(alias) || File.Exists(alias)) return null;

        // Windows PowerShell's file-system provider creates a directory junction
        // without symlink privileges. Path data never becomes command text.
        var shell = new ProcessStartInfo(Path.Combine(Environment.SystemDirectory,
            "WindowsPowerShell", "v1.0", "powershell.exe"))
        {
            UseShellExecute = false, CreateNoWindow = true, WindowStyle = ProcessWindowStyle.Hidden,
            WorkingDirectory = Environment.SystemDirectory,
            RedirectStandardOutput = true, RedirectStandardError = true
        };
        shell.Environment["CQYH_PATH_LINK"] = alias;
        shell.Environment["CQYH_PATH_TARGET"] = original;
        foreach (var arg in new[] { "-NoLogo","-NoProfile","-NonInteractive","-Command",
            "Microsoft.PowerShell.Management\\New-Item -ItemType Junction -Path $env:CQYH_PATH_LINK -Target ([System.Management.Automation.WildcardPattern]::Escape($env:CQYH_PATH_TARGET)) -ErrorAction Stop | Out-Null" })
            shell.ArgumentList.Add(arg);
        using var job = Process.Start(shell);
        if (job == null) return null;
        var stdout = job.StandardOutput.ReadToEndAsync();
        var stderr = job.StandardError.ReadToEndAsync();
        await job.WaitForExitAsync(ct).WaitAsync(TimeSpan.FromSeconds(12),ct);
        await Task.WhenAll(stdout, stderr);
        return PointsTo(alias,original) ? alias : null;
    }

    internal static async Task<string> ResolveAsync(string path, Action<string> log, CancellationToken ct)
    {
        ct.ThrowIfCancellationRequested();
        var original = Normalize(path);
        if (Simple(original)) return original;
        try
        {
            var shortPath = Short(original);
            var compatible = shortPath ?? await JunctionAsync(original, Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), ct);
            ct.ThrowIfCancellationRequested();
            if (compatible != null)
            {
                ClientRootDirectory.Require(compatible);
                log(shortPath == null ? "已启用中文目录兼容模式（目录链接）。" : "已启用中文目录兼容模式（短路径）。");
                return compatible;
            }
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or Win32Exception or TimeoutException or NotSupportedException)
        {
            log("兼容路径不可用（" + ex.GetType().Name + "）。");
        }
        log("使用原始 Unicode 客户端路径。");
        return original;
    }
}

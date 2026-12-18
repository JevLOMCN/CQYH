using System.Diagnostics;
using System.Text;
using System.Text.RegularExpressions;

namespace CqyhConsole.Core;

public static class PythonFinder
{
    public static string? Find()
    {
        foreach (var candidate in CandidatesFromWhere("python"))
            if (IsUsable(candidate)) return candidate;
        foreach (var candidate in CandidatesFromWhere("py"))
            if (IsUsable(candidate)) return candidate;
        foreach (var candidate in CandidatesFromPyList())
            if (IsUsable(candidate)) return candidate;
        foreach (var candidate in CommonInstallLocations())
            if (IsUsable(candidate)) return candidate;
        return null;
    }

    public static bool IsUsable(string? path)
    {
        if (string.IsNullOrWhiteSpace(path)) return false;
        try
        {
            path = ConsoleSettings.Normalize(path);
            if (!File.Exists(path)) return false;
            // reject Windows Store stub that opens Microsoft Store
            var info = new FileInfo(path);
            if (info.Length < 1024 && path.Contains(@"WindowsApps", StringComparison.OrdinalIgnoreCase))
                return false;
            return true;
        }
        catch { return false; }
    }

    static IEnumerable<string> CandidatesFromWhere(string command)
    {
        var text = Run("where.exe", command);
        if (string.IsNullOrWhiteSpace(text)) yield break;
        foreach (var line in text.Split('\n'))
        {
            var p = line.Trim().Trim('"');
            if (p.EndsWith(".exe", StringComparison.OrdinalIgnoreCase))
                yield return p;
        }
    }

    static IEnumerable<string> CandidatesFromPyList()
    {
        var text = Run("py.exe", "-0p");
        if (string.IsNullOrWhiteSpace(text))
            text = Run("py", "-0p");
        if (string.IsNullOrWhiteSpace(text)) yield break;
        foreach (Match m in Regex.Matches(text, @"[A-Za-z]:\\[^\r\n]*python\.exe", RegexOptions.IgnoreCase))
            yield return m.Value.Trim();
        foreach (var line in text.Split('\n'))
        {
            var p = line.Trim();
            var idx = p.IndexOf(@":\", StringComparison.Ordinal);
            if (idx > 0)
            {
                p = p[(idx - 1)..].Trim().Trim('"');
                if (p.EndsWith(".exe", StringComparison.OrdinalIgnoreCase))
                    yield return p;
            }
        }
    }

    static IEnumerable<string> CommonInstallLocations()
    {
        // Prefer real machine installs. Codex cache is last-resort only (never write it into server.ps1 as the sole path).
        var roots = new[]
        {
            Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "Programs", "Python"),
            Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles),
            Environment.GetFolderPath(Environment.SpecialFolder.ProgramFilesX86),
            @"C:\Python314", @"C:\Python313", @"C:\Python312", @"C:\Python311", @"C:\Python310",
        };
        foreach (var root in roots.Where(Directory.Exists))
        {
            string[] hits;
            try { hits = Directory.GetFiles(root, "python.exe", SearchOption.AllDirectories); }
            catch { continue; }
            foreach (var hit in hits
                         .Where(h => !h.Contains(@"WindowsApps", StringComparison.OrdinalIgnoreCase))
                         .OrderByDescending(File.GetLastWriteTimeUtc).Take(8))
                yield return hit;
        }

        var codex = Environment.ExpandEnvironmentVariables(
            @"%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe");
        if (File.Exists(codex))
            yield return codex;
    }

    static string? Run(string fileName, string args)
    {
        try
        {
            var info = new ProcessStartInfo(fileName, args)
            {
                UseShellExecute = false,
                CreateNoWindow = true,
                RedirectStandardOutput = true,
                RedirectStandardError = true,
                StandardOutputEncoding = Encoding.Default,
            };
            using var p = Process.Start(info);
            if (p == null) return null;
            var stdout = p.StandardOutput.ReadToEnd();
            _ = p.StandardError.ReadToEnd();
            if (!p.WaitForExit(8000))
            {
                try { p.Kill(true); } catch { }
                return null;
            }
            return p.ExitCode == 0 || stdout.Length > 0 ? stdout : null;
        }
        catch { return null; }
    }
}

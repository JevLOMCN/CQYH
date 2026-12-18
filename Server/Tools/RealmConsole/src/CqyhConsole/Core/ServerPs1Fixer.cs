using System.Diagnostics;
using System.Text;
using System.Text.RegularExpressions;

namespace CqyhConsole.Core;

/// <summary>
/// Rewrites runtime\server.ps1 so it never hard-codes a missing Codex cache Python path.
/// Writes UTF-8 with BOM + ASCII-only script body so Windows PowerShell 5.1 can parse it.
/// </summary>
public static class ServerPs1Fixer
{
    public const string CodexCacheNeedle = @"\.cache\codex-runtimes";
    public const string CodexCacheNeedleAlt = ".cache/codex-runtimes";

    static readonly UTF8Encoding Utf8Bom = new(encoderShouldEmitUTF8Identifier: true);

    public static bool ContainsHardCodedCodexPython(string text)
    {
        if (string.IsNullOrEmpty(text)) return false;
        return Regex.IsMatch(
            text,
            @"['""][^'""]*codex-runtimes[^'""]*python\.exe['""]",
            RegexOptions.IgnoreCase | RegexOptions.CultureInvariant);
    }

    public static string? ResolvePython(ConsoleSettings settings)
    {
        if (PythonFinder.IsUsable(settings.Python))
            return ConsoleSettings.Normalize(settings.Python);
        return PythonFinder.Find();
    }

    public static bool IsCodexCachePath(string? path) =>
        !string.IsNullOrWhiteSpace(path)
        && (path.Contains(CodexCacheNeedle, StringComparison.OrdinalIgnoreCase)
            || path.Contains(CodexCacheNeedleAlt, StringComparison.OrdinalIgnoreCase));

    public static string LoadTemplate()
    {
        foreach (var candidate in TemplateCandidates())
        {
            if (!File.Exists(candidate)) continue;
            var text = File.ReadAllText(candidate);
            if (text.Contains("Resolve-CqyhPython", StringComparison.Ordinal)
                && text.Contains("control.py", StringComparison.Ordinal)
                && !ContainsNonAscii(text))
                return NormalizeNewlines(text);
        }
        return BuiltInTemplate();
    }

    public static string BuildScript(string? preferredPython = null)
    {
        _ = preferredPython; // never splice into body — avoids quote breakage
        return LoadTemplate();
    }

    public static bool TryParseFile(string path, out string? error)
    {
        error = null;
        try
        {
            if (!File.Exists(path))
            {
                error = "missing " + path;
                return false;
            }

            // Use Windows PowerShell 5.1 parser — same engine that runs server.ps1 at start.
            var psi = new ProcessStartInfo("powershell.exe")
            {
                UseShellExecute = false,
                CreateNoWindow = true,
                RedirectStandardOutput = true,
                RedirectStandardError = true,
                ArgumentList =
                {
                    "-NoProfile",
                    "-NonInteractive",
                    "-Command",
                    "$e=$null; $null=$null; " +
                    "[void][System.Management.Automation.Language.Parser]::ParseFile(" +
                    Literal(path) + ", [ref]$null, [ref]$e); " +
                    "if ($e -and $e.Count -gt 0) { $e | ForEach-Object { $_.ToString() }; exit 1 } else { exit 0 }",
                },
            };
            using var p = Process.Start(psi);
            if (p == null)
            {
                error = "无法启动 powershell.exe 做语法检查";
                return false;
            }
            var stdout = p.StandardOutput.ReadToEnd();
            var stderr = p.StandardError.ReadToEnd();
            if (!p.WaitForExit(15000))
            {
                try { p.Kill(true); } catch { }
                error = "powershell 语法检查超时";
                return false;
            }
            if (p.ExitCode == 0) return true;
            error = (stdout + " " + stderr).Trim();
            if (string.IsNullOrWhiteSpace(error)) error = "ParseFile exit " + p.ExitCode;
            return false;
        }
        catch (Exception ex)
        {
            error = ex.Message;
            return false;
        }
    }

    public static bool TryParse(string scriptText, out string? error)
    {
        var tmp = Path.Combine(Path.GetTempPath(), "cqyh-server-ps1-" + Guid.NewGuid().ToString("N") + ".ps1");
        try
        {
            File.WriteAllText(tmp, scriptText, Utf8Bom);
            return TryParseFile(tmp, out error);
        }
        finally
        {
            try { File.Delete(tmp); } catch { }
        }
    }

    public static (bool Changed, string Message) Ensure(ConsoleSettings settings, string? runtimeRoot = null)
    {
        var root = string.IsNullOrWhiteSpace(runtimeRoot)
            ? ConsoleSettings.Normalize(settings.RuntimeRoot)
            : ConsoleSettings.Normalize(runtimeRoot);
        var path = Path.Combine(root, "server.ps1");
        if (!Directory.Exists(root))
            return (false, "运行目录不存在：" + root);

        string? existing = null;
        if (File.Exists(path))
        {
            try { existing = File.ReadAllText(path); }
            catch (Exception ex) { return (false, "无法读取 server.ps1：" + ex.Message); }
        }

        var python = ResolvePython(settings);
        WritePythonMarker(root, python);

        var parseOk = existing != null && TryParseFile(path, out var parseErr);
        var needsRewrite = existing == null
                           || !parseOk
                           || ContainsHardCodedCodexPython(existing)
                           || !existing.Contains("Resolve-CqyhPython", StringComparison.Ordinal)
                           || ContainsNonAscii(existing);

        if (!needsRewrite)
            return (false, "server.ps1 已可用（语法正确，无 Codex 硬编码路径）。");

        var script = BuildScript(python);
        if (!TryParse(script, out var buildErr))
            return (false, "内置 server.ps1 模板自身无法解析，已中止写入：" + buildErr);

        try
        {
            string? backupName = null;
            if (File.Exists(path))
            {
                backupName = "server.ps1.bak-codex-" + DateTime.Now.ToString("yyyyMMddHHmmss");
                File.Copy(path, Path.Combine(root, backupName), overwrite: false);
            }

            File.WriteAllText(path, script, Utf8Bom);

            if (!TryParseFile(path, out var afterErr))
            {
                if (backupName != null)
                {
                    var bak = Path.Combine(root, backupName);
                    if (File.Exists(bak))
                        File.Copy(bak, path, overwrite: true);
                }
                return (false, "写入后 server.ps1 仍无法解析，已回滚：" + afterErr);
            }

            return (true,
                "已重写 server.ps1（UTF-8 BOM / ASCII，可解析）" +
                (backupName != null ? "，备份 " + backupName : "") +
                "。Python 按 CQYH_PYTHON / .cqyh-python / PATH 解析。");
        }
        catch (Exception ex)
        {
            return (false, "改写 server.ps1 失败：" + ex.Message);
        }
    }

    public static bool ScriptLooksHardCodedCodex(string runtimeRoot)
    {
        try
        {
            var path = Path.Combine(ConsoleSettings.Normalize(runtimeRoot), "server.ps1");
            if (!File.Exists(path)) return false;
            return ContainsHardCodedCodexPython(File.ReadAllText(path));
        }
        catch { return false; }
    }

    public static bool ScriptHasParseError(string runtimeRoot, out string? error) =>
        !TryParseFile(Path.Combine(ConsoleSettings.Normalize(runtimeRoot), "server.ps1"), out error);

    static string Literal(string path) =>
        "'" + path.Replace("'", "''") + "'";

    static bool ContainsNonAscii(string text)
    {
        foreach (var ch in text)
            if (ch > 127) return true;
        return false;
    }

    static void WritePythonMarker(string root, string? python)
    {
        try
        {
            var marker = Path.Combine(root, ".cqyh-python");
            if (python != null && !IsCodexCachePath(python) && PythonFinder.IsUsable(python))
            {
                File.WriteAllText(marker, ConsoleSettings.Normalize(python) + Environment.NewLine, new UTF8Encoding(false));
                return;
            }
            if (File.Exists(marker) && IsCodexCachePath(File.ReadAllText(marker)))
                File.Delete(marker);
        }
        catch { }
    }

    static IEnumerable<string> TemplateCandidates()
    {
        var baseDir = AppContext.BaseDirectory;
        yield return Path.Combine(baseDir, "Templates", "server.ps1");
        yield return Path.Combine(baseDir, "server.ps1");
        yield return Path.GetFullPath(Path.Combine(baseDir, "..", "..", "..", "Templates", "server.ps1"));
    }

    static string NormalizeNewlines(string text)
    {
        text = text.Replace("\r\n", "\n").Replace('\r', '\n');
        return text.Replace("\n", "\r\n");
    }

    static string BuiltInTemplate() =>
        "param([string]$Action = 'Status')\r\n" +
        "$ErrorActionPreference = 'Stop'\r\n" +
        "\r\n" +
        "function Resolve-CqyhPython {\r\n" +
        "    if ($env:CQYH_PYTHON -and (Test-Path -LiteralPath $env:CQYH_PYTHON)) { return $env:CQYH_PYTHON }\r\n" +
        "    $marker = Join-Path $PSScriptRoot '.cqyh-python'\r\n" +
        "    if (Test-Path -LiteralPath $marker) {\r\n" +
        "        $p = (Get-Content -LiteralPath $marker -Raw).Trim()\r\n" +
        "        if ($p -and ($p -notmatch 'codex-runtimes') -and (Test-Path -LiteralPath $p)) { return $p }\r\n" +
        "    }\r\n" +
        "    $cmd = Get-Command python.exe -ErrorAction SilentlyContinue\r\n" +
        "    if ($cmd -and $cmd.Source -and ($cmd.Source -notmatch 'WindowsApps') -and (Test-Path -LiteralPath $cmd.Source)) { return $cmd.Source }\r\n" +
        "    $roots = @((Join-Path $env:LOCALAPPDATA 'Programs\\Python'), 'C:\\Python312', 'C:\\Python311', (Join-Path $env:ProgramFiles 'Python312'))\r\n" +
        "    foreach ($root in $roots) {\r\n" +
        "        if (-not $root) { continue }\r\n" +
        "        if (-not (Test-Path -LiteralPath $root)) { continue }\r\n" +
        "        $hit = Get-ChildItem -LiteralPath $root -Filter python.exe -Recurse -ErrorAction SilentlyContinue |\r\n" +
        "            Where-Object { $_.FullName -notmatch 'WindowsApps' } |\r\n" +
        "            Select-Object -First 1 -ExpandProperty FullName\r\n" +
        "        if ($hit) { return $hit }\r\n" +
        "    }\r\n" +
        "    throw 'python.exe not found. Set Python in console setup, or install Python 3.11+ and add it to PATH.'\r\n" +
        "}\r\n" +
        "\r\n" +
        "$Python = Resolve-CqyhPython\r\n" +
        "& $Python (Join-Path $PSScriptRoot 'control.py') ($Action.ToLowerInvariant())\r\n" +
        "if ($LASTEXITCODE -ne 0) { throw 'Control command failed' }\r\n" +
        "if ($Action -eq 'Start') {\r\n" +
        "    $end = (Get-Date).AddMinutes(15)\r\n" +
        "    do {\r\n" +
        "        $s = (& $Python (Join-Path $PSScriptRoot 'control.py') status) | ConvertFrom-Json\r\n" +
        "        if ($s.ready) { exit 0 }\r\n" +
        "        Start-Sleep -Seconds 2\r\n" +
        "    } while ((Get-Date) -lt $end)\r\n" +
        "    throw 'READY timeout'\r\n" +
        "}\r\n";
}

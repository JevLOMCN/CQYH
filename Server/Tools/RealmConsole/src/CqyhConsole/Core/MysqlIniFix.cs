using System.Text;



namespace CqyhConsole.Core;



/// <summary>

/// Rewrites absolute my.ini paths to the current runtime/release layout after the package is copied

/// (e.g. from D:\1.05\releases\... to C:\CQYH2\...). Wrong basedir/datadir/log-error is a common cause

/// of "Started mysql" followed by "Port 33360 did not open".

/// </summary>

public static class MysqlIniFix

{

    public static string ExpectedBasedir(string runtimeRoot) =>

        Path.Combine(runtimeRoot, "vendor", "mysql-26.10.0-winx64");



    public static string ExpectedDatadir(string runtimeRoot)

    {

        var releaseRoot = Directory.GetParent(runtimeRoot)?.FullName ?? runtimeRoot;

        return Path.Combine(releaseRoot, "data", "mysql");

    }

    /// <summary>Filesystem identity, distinct from the raw my.ini escaping/write-format check.</summary>
    public static bool SameDirectory(string current, string expected)
    {
        if (string.IsNullOrWhiteSpace(current) || string.IsNullOrWhiteSpace(expected)) return false;
        if (current.IndexOfAny(new[] { '\r', '\n', '\t' }) >= 0 || expected.IndexOfAny(new[] { '\r', '\n', '\t' }) >= 0) return false;
        try
        {
            string Normalize(string value) => ConsoleSettings.Normalize(Native.FinalPath(ConsoleSettings.Normalize(value.Trim().Trim('"'))));
            return string.Equals(Normalize(current), Normalize(expected), StringComparison.OrdinalIgnoreCase);
        }
        catch (Exception ex) when (ex is ArgumentException or NotSupportedException or IOException or UnauthorizedAccessException) { return false; }
    }

    /// <summary>Shared by environment diagnosis and wipe eligibility; never changes configuration.</summary>
    public static (bool Ok, string Current, string Expected, string Message) CheckDataDirectory(string runtimeRoot)
    {
        var ini = DbConfig.LoadMysqlIni(new ConsoleSettings { RuntimeRoot = runtimeRoot });
        var expected = ExpectedDatadir(runtimeRoot);
        var current = ini?.DataDir ?? "";
        string reason = ini == null ? "缺少my.ini。" : string.IsNullOrWhiteSpace(current) ? "my.ini缺少datadir。" :
            !SameDirectory(current, expected) ? "datadir与当前分区的数据目录不一致。" :
            !Directory.Exists(current) ? "datadir配置正确，但目录不存在；请核对是否已完成数据库初始化。" : "数据目录与当前分区一致。";
        bool ok = ini != null && SameDirectory(current, expected) && Directory.Exists(current);
        var message = reason + "\n当前配置：" + (current.Length == 0 ? "（空）" : current) +
            "\n本区期望：" + expected + "\n配置文件：" + Path.Combine(runtimeRoot, "my.ini");
        return (ok, current, expected, message);
    }



    public static string ExpectedErrorLog(string runtimeRoot) =>

        Path.Combine(runtimeRoot, "logs", "mysql-error.log");



    public static string ExpectedPidFile(string runtimeRoot) =>

        Path.Combine(runtimeRoot, "mysql.pid");



    /// <summary>

    /// Align my.ini to this runtime. Safe to call repeatedly (no-op when already aligned).

    /// Changes are described as 「键: 旧 → 新」 for the run log.

    /// </summary>

    public static (bool Changed, string Message, List<string> Changes) EnsureLocalPaths(string runtimeRoot)

    {

        var changes = new List<string>();

        if (string.IsNullOrWhiteSpace(runtimeRoot) || !Directory.Exists(runtimeRoot))

            return (false, "运行目录不存在，无法校正 my.ini：" + runtimeRoot, changes);



        var iniPath = Path.Combine(runtimeRoot, "my.ini");

        if (!File.Exists(iniPath))

            return (false, "缺少 my.ini：" + iniPath, changes);



        Directory.CreateDirectory(Path.Combine(runtimeRoot, "logs"));



        var basedir = ExpectedBasedir(runtimeRoot);

        var datadir = ExpectedDatadir(runtimeRoot);

        var errorLog = ExpectedErrorLog(runtimeRoot);

        var pidFile = ExpectedPidFile(runtimeRoot);



        var lines = File.ReadAllLines(iniPath, Encoding.UTF8).ToList();

        bool changed = false;

        changed |= SetKey(lines, "basedir", ToIni(basedir), changes);

        changed |= SetKey(lines, "datadir", ToIni(datadir), changes);

        changed |= SetKey(lines, "log-error", ToIni(errorLog), changes);

        changed |= SetKey(lines, "pid-file", ToIni(pidFile), changes);



        // Keep an explicit port; default 33360 when the stock package omitted it.

        if (!lines.Any(l => l.TrimStart().StartsWith("port=", StringComparison.OrdinalIgnoreCase)))

        {

            int idx = lines.FindIndex(l => l.Trim().Equals("[mysqld]", StringComparison.OrdinalIgnoreCase));

            if (idx >= 0) { lines.Insert(idx + 1, "port=33360"); changes.Add("port: （缺省） → 33360"); changed = true; }

            else { lines.Insert(0, "port=33360"); changes.Add("port: （缺省） → 33360"); changed = true; }

        }



        // Publish-package MySQL is loopback-only; missing bind-address can confuse remote Host tests.

        if (!lines.Any(l => l.TrimStart().StartsWith("bind-address", StringComparison.OrdinalIgnoreCase)))

        {

            int idx = lines.FindIndex(l => l.Trim().Equals("[mysqld]", StringComparison.OrdinalIgnoreCase));

            if (idx >= 0) { lines.Insert(idx + 1, "bind-address=127.0.0.1"); changes.Add("bind-address: （缺省） → 127.0.0.1"); changed = true; }

        }



        if (!changed)

            return (false, "my.ini 路径已对齐当前 runtime/data，无需修改。", changes);



        var backup = iniPath + ".bak-" + DateTime.Now.ToString("yyyyMMdd-HHmmss");

        File.Copy(iniPath, backup, overwrite: false);

        File.WriteAllLines(iniPath, lines, new UTF8Encoding(encoderShouldEmitUTF8Identifier: false));

        var summary = "已自动校正 my.ini（备份 " + Path.GetFileName(backup) + "）：\n- " + string.Join("\n- ", changes);

        return (true, summary, changes);

    }



    /// <summary>One-shot align used by setup / page enter / start-db. Returns null when nothing changed.</summary>

    public static string? AlignRuntimePaths(string runtimeRoot)

    {

        var (changed, message, _) = EnsureLocalPaths(runtimeRoot);

        return changed ? message : null;

    }



    /// <summary>

    /// If the selected runtime still has the old control.py (no wait_mysql / error-log dump),

    /// copy the fixed script from releaseRoot\runtime\control.py.

    /// </summary>

    public static (bool Changed, string Message) EnsureUpdatedControlPy(string runtimeRoot, string? releaseRoot)

    {

        var target = Path.Combine(runtimeRoot, "control.py");

        if (!File.Exists(target))

            return (false, "缺少 control.py：" + target);

        var current = File.ReadAllText(target);

        // Newest builds also isolate THIS start-db attempt's error-log bytes (no stale SHUTDOWN),
        // rewrite my.ini paths with forward slashes (avoid MySQL \r escape), and adopt a healthy listener.
        bool hasAttemptLog = current.Contains("def begin_mysql_start_attempt(", StringComparison.Ordinal)
            && current.Contains("def dump_mysql_error_log_for_attempt(", StringComparison.Ordinal);
        bool hasStableCheck = current.Contains("def confirm_mysql_stable(", StringComparison.Ordinal)
            && current.Contains("def audit_mysql_stop(", StringComparison.Ordinal);
        bool hasSlashFix = current.Contains("def ensure_mysql_ini_paths(", StringComparison.Ordinal)
            && current.Contains("def try_adopt_existing_mysql(", StringComparison.Ordinal);
        bool hasHardAdopt = current.Contains("def mysqladmin_ping(", StringComparison.Ordinal)
            && current.Contains("def force_free_mysql_port(", StringComparison.Ordinal)
            && current.Contains("def collect_mysql_port_pids(", StringComparison.Ordinal)
            && current.Contains("Must NEVER return False while the port is open", StringComparison.Ordinal)
            && current.Contains("本次启动进程已退出，但端口", StringComparison.Ordinal);
        if (current.Contains("def wait_mysql(", StringComparison.Ordinal) && hasStableCheck && hasAttemptLog && hasSlashFix && hasHardAdopt)
            return (false, "control.py 已包含 wait_mysql / 稳态校验 / 正斜杠修复 / 强制接管（禁止双开）。");

        string? source = null;
        foreach (var candidate in new[]
                 {
                     Path.Combine(AppContext.BaseDirectory, "Templates", "control.py"),
                     !string.IsNullOrWhiteSpace(releaseRoot) ? Path.Combine(releaseRoot, "runtime", "control.py") : "",
                 })
        {
            if (string.IsNullOrWhiteSpace(candidate) || !File.Exists(candidate)) continue;
            if (string.Equals(ConsoleSettings.Normalize(candidate), ConsoleSettings.Normalize(target), StringComparison.OrdinalIgnoreCase))
                continue;
            var candidateText = File.ReadAllText(candidate);
            if (candidateText.Contains("def begin_mysql_start_attempt(", StringComparison.Ordinal) &&
                candidateText.Contains("def dump_mysql_error_log_for_attempt(", StringComparison.Ordinal) &&
                candidateText.Contains("def ensure_mysql_ini_paths(", StringComparison.Ordinal) &&
                candidateText.Contains("def mysqladmin_ping(", StringComparison.Ordinal) &&
                candidateText.Contains("def collect_mysql_port_pids(", StringComparison.Ordinal) &&
                candidateText.Contains("def force_free_mysql_port(", StringComparison.Ordinal) &&
                candidateText.Contains("def try_adopt_existing_mysql(", StringComparison.Ordinal) &&
                candidateText.Contains("本次启动进程已退出，但端口", StringComparison.Ordinal) &&
                candidateText.Contains("def wait_mysql(", StringComparison.Ordinal))
            {
                source = candidate;
                break;
            }
        }

        if (source == null)
        {
            if (!hasHardAdopt || !hasSlashFix)
                return (false,
                    "当前 control.py 缺强制接管/禁止双开（mysqladmin_ping / force_free_mysql_port）。请更新发布包 runtime\\control.py，或使用本控制台 Templates\\control.py。\n" + target);
            if (!hasAttemptLog)
                return (false,
                    "当前 control.py 缺本次 error-log 截取（begin_mysql_start_attempt）。请更新发布包 runtime\\control.py，或使用本控制台 Templates\\control.py。\n" + target);
            if (current.Contains("def wait_mysql(", StringComparison.Ordinal) && !hasStableCheck)
                return (false,
                    "当前 control.py 缺 confirm_mysql_stable / 停库审计。请把发布包里已修复的 runtime\\control.py 拷到：\n" + target);
            return (false,
                "当前 control.py 较旧（失败时不会 dump mysql-error.log）。请把发布包里已修复的 runtime\\control.py 拷到：\n" + target);
        }

        var backup = target + ".bak-" + DateTime.Now.ToString("yyyyMMdd-HHmmss");

        File.Copy(target, backup, overwrite: false);

        File.Copy(source, target, overwrite: true);

        return (true, "已用已修复的 control.py 覆盖旧脚本（备份 " + Path.GetFileName(backup) + "）。失败时只打印本次 error-log 增量，避免旧 SHUTDOWN 误导。");

    }



    public static List<string> DiagnosePaths(string runtimeRoot)

    {

        var tips = new List<string>();

        var ini = DbConfig.LoadMysqlIni(new ConsoleSettings { RuntimeRoot = runtimeRoot });

        if (ini == null)

        {

            tips.Add("缺少 my.ini");

            return tips;

        }

        var expectedBase = ExpectedBasedir(runtimeRoot);

        var expectedData = ExpectedDatadir(runtimeRoot);

        var expectedLog = ExpectedErrorLog(runtimeRoot);

        if (!string.IsNullOrEmpty(ini.BaseDir) &&

            !string.Equals(ConsoleSettings.Normalize(ini.BaseDir), ConsoleSettings.Normalize(expectedBase), StringComparison.OrdinalIgnoreCase))

            tips.Add("basedir 未对齐：\n  当前 " + ini.BaseDir + "\n  期望 " + expectedBase);

        var dataCheck = CheckDataDirectory(runtimeRoot);
        if (!dataCheck.Ok) tips.Add(dataCheck.Message);

        if (!string.IsNullOrEmpty(ini.ErrorLog) &&

            !string.Equals(ConsoleSettings.Normalize(ini.ErrorLog), ConsoleSettings.Normalize(expectedLog), StringComparison.OrdinalIgnoreCase))

            tips.Add("log-error 未对齐：\n  当前 " + ini.ErrorLog + "\n  期望 " + expectedLog);

        if (!string.IsNullOrEmpty(ini.BaseDir) && !Directory.Exists(ini.BaseDir))

            tips.Add("basedir 目录不存在：" + ini.BaseDir);


        if (!string.IsNullOrEmpty(ini.BaseDir) && !Directory.Exists(Path.Combine(ini.BaseDir, "share")))

            tips.Add("basedir 不完整（缺 share），vendor MySQL 可能拷贝不全");

        if (LooksCorrupted(runtimeRoot))

            tips.Add("my.ini 路径含反斜杠或控制字符：MySQL 会把 \\r 当成回车，把 runtime 截成「v2」+「untime」。请校正为正斜杠 C:/.../runtime/...");

        if (!string.IsNullOrEmpty(ini.ErrorLog))

        {

            var logDir = Path.GetDirectoryName(ini.ErrorLog);

            if (!string.IsNullOrEmpty(logDir) && !Directory.Exists(logDir))

                tips.Add("log-error 目录不存在，mysqld 可能无法写日志：" + logDir);

        }

        return tips;

    }



    static bool SetKey(List<string> lines, string key, string value, List<string> changes)

    {

        for (int i = 0; i < lines.Count; i++)

        {

            var t = lines[i].TrimStart();

            if (t.StartsWith(key + "=", StringComparison.OrdinalIgnoreCase) ||

                t.StartsWith(key + " =", StringComparison.OrdinalIgnoreCase))

            {

                var current = lines[i].Split('=', 2).Length > 1 ? lines[i].Split('=', 2)[1].Trim().Trim('"') : "";

                // MySQL option files treat \r \n \t \b \s \\ as escapes. A Windows path like
                // ...\runtime\... becomes "...\v2" + CR + "untime\..." and breaks share/ICU.
                // Always rewrite to forward slashes even when the filesystem path already matches.
                if (PathValuesMatch(current, value))

                    return false;

                lines[i] = key + "=" + value;

                changes.Add(key + ": " + (string.IsNullOrEmpty(current) ? "（空）" : current) + " → " + value);

                return true;

            }

        }

        int idx = lines.FindIndex(l => l.Trim().Equals("[mysqld]", StringComparison.OrdinalIgnoreCase));

        if (idx >= 0) lines.Insert(idx + 1, key + "=" + value);

        else lines.Insert(0, key + "=" + value);

        changes.Add(key + ": （缺省） → " + value);

        return true;

    }



    /// <summary>Forward-slash absolute path for my.ini. Never write Windows backslashes.</summary>
    public static string ToIni(string path) => ConsoleSettings.Normalize(path).Replace('\\', '/');

    /// <summary>
    /// True only when current already uses safe forward-slash form and resolves to the same path as desired.
    /// Backslashes, CR/LF/TAB inside the value, or slash-style mismatch always force a rewrite.
    /// </summary>
    public static bool PathValuesMatch(string current, string desired)
    {
        if (string.IsNullOrEmpty(current)) return false;
        if (current.IndexOfAny(new[] { '\\', '\r', '\n', '\t' }) >= 0) return false;
        if (desired.IndexOf('\\') >= 0) return false;
        return string.Equals(
            ConsoleSettings.Normalize(current.Replace('/', '\\')),
            ConsoleSettings.Normalize(desired.Replace('/', '\\')),
            StringComparison.OrdinalIgnoreCase);
    }

    /// <summary>Detect my.ini path lines that MySQL would mis-parse (\r truncating runtime, etc.).</summary>
    public static bool LooksCorrupted(string runtimeRoot)
    {
        var iniPath = Path.Combine(runtimeRoot, "my.ini");
        if (!File.Exists(iniPath)) return false;
        try
        {
            var text = File.ReadAllText(iniPath, Encoding.UTF8);
            foreach (var raw in text.Split(new[] { "\r\n", "\n", "\r" }, StringSplitOptions.None))
            {
                var line = raw.Trim();
                if (line.Length == 0 || line[0] is '#' or ';' || !line.Contains('=')) continue;
                var key = line.Split('=', 2)[0].Trim().ToLowerInvariant();
                if (key is not ("basedir" or "datadir" or "log-error" or "pid-file")) continue;
                var val = line.Split('=', 2)[1].Trim().Trim('"');
                if (val.IndexOfAny(new[] { '\\', '\r', '\n', '\t' }) >= 0) return true;
                // Already-truncated symptom: ends at ...v2 then next physical line starts with untime\
                if (val.EndsWith("v2", StringComparison.OrdinalIgnoreCase) &&
                    !Directory.Exists(val.Replace('/', '\\')))
                    return true;
            }
        }
        catch { return false; }
        return false;
    }

}

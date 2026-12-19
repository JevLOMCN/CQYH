using System.Diagnostics;

namespace CqyhConsole.Core;

public enum LifecycleAction { Start, Stop, StartDb }

/// <summary>
/// Runs the runtime's own scripts so start/stop keep the Guard-save shutdown order.
/// StartDb uses control.py start-db (MySQL only). The script is never killed from here.
/// </summary>
public sealed class LifecycleRunner
{
    readonly ConsoleSettings settings;
    int busy;
    int emergency;
    readonly object activeGate=new();
    int activePid;
    ProcessIdentity? activeIdentity;
    string activeRoot="";

    public LifecycleRunner(ConsoleSettings settings) => this.settings = settings;

    public bool Busy => Volatile.Read(ref busy) != 0 || Volatile.Read(ref emergency)!=0;
    internal void BeginEmergency()=>Interlocked.Exchange(ref emergency,1);
    internal void EndEmergency()=>Interlocked.Exchange(ref emergency,0);
    internal (int Pid,ProcessIdentity Identity)? ActiveCommand(string root)
    {
        lock(activeGate){return activeIdentity is {} identity&&MysqlIniFix.SameDirectory(activeRoot,root)?(activePid,identity):null;}
    }
    public LifecycleAction? Current { get; private set; }

    /// <summary>Lines emitted by the most recent RunAsync (stdout/stderr pumps), newest last.</summary>
    public IReadOnlyList<string> LastLines { get; private set; } = Array.Empty<string>();

    /// <summary>True when the last start failed with STATUS_DLL_NOT_FOUND on a native WS server (not account).</summary>
    public bool LastStartFailureIsNativeDllMissing => TryParseNativeDllFailure(LastLines) != null;

    public event Action<string>? Line;

    public string? CheckReady(LifecycleAction action = LifecycleAction.Start)
    {
        if (!File.Exists(settings.Python))
            return "找不到 Python：" + settings.Python + "。在 console.json 里改 python 路径，或到「目录与入口」重新探测。";
        var root = settings.RuntimeRoot;
        if (action == LifecycleAction.StartDb)
        {
            if (!File.Exists(Path.Combine(root, "control.py")))
                return "运行目录里没有 control.py，无法单独启动数据库：" + root;
            return null;
        }
        if (!File.Exists(Path.Combine(root, "ws_runtime.py")))
            return "运行目录里没有 ws_runtime.py：" + root;
        if (action == LifecycleAction.Start)
        {
            // Account process must be able to start before bindability / fallback checks.
            var runtimeBlock = AccountServerRuntime.MissingRuntimeBlockReason(root);
            if (runtimeBlock != null) return runtimeBlock;

            var ep = EndpointConfig.Load(settings);
            var sync = EndpointConfig.EndpointSyncHint(settings);
            if (sync != null && sync.Contains("不一致", StringComparison.Ordinal))
                return sync;
            // Hard-block only when entry IP is not bindable AND this runtime still lacks 0.0.0.0 fallback.
            // UI should offer AccountServerFallback one-click deploy instead of a dead-end dialog.
            return AccountServerFallback.MissingFallbackBlockReason(root, ep.PublicIp);
        }
        return null;
    }

    /// <summary>Rewrite server.ps1 if it still hard-codes a missing Codex Python path.</summary>
    public (bool Changed, string Message) EnsureServerPs1() => ServerPs1Fixer.Ensure(settings);

    public bool AccountServerHasAnyFallback() =>
        AccountServerFallback.SupportsAnyFallback(settings.RuntimeRoot);

    public async Task<int> RunAsync(LifecycleAction action, string? workingRoot = null, bool force = false)
    {
        if (Interlocked.Exchange(ref busy, 1) != 0)
            throw new InvalidOperationException("已有启动或停止在进行，等它结束");
        Current = action;
        var root = string.IsNullOrWhiteSpace(workingRoot) ? settings.RuntimeRoot : workingRoot;
        var captured = new List<string>();
        var accountLog = new FileInfo(Path.Combine(root, "logs", "ws-account-stderr.log"));
        var logStart = accountLog.Exists ? accountLog.Length : 0L;
        void Capture(string text)
        {
            lock (captured) captured.Add(text);
            Line?.Invoke(text);
        }
        try
        {
            if (action is LifecycleAction.Start or LifecycleAction.StartDb)
            {
                HiddenLaunchPolicy.Apply(root);
                HiddenLaunchPolicy.Watch(settings,root);
            }
            // ws_runtime start eventually shells server.ps1 → control.py; purge Codex-hardcoded Python first.
            if (action is LifecycleAction.Start or LifecycleAction.Stop)
            {
                var (changed, fixMsg) = ServerPs1Fixer.Ensure(settings, root);
                if (changed) Capture(fixMsg);
                else if (ServerPs1Fixer.ScriptLooksHardCodedCodex(root))
                    Capture("警告：" + fixMsg);
            }

            string script;
            string verb;
            if (action == LifecycleAction.StartDb)
            {
                script = Path.Combine(root, "control.py");
                verb = "start-db";
            }
            else
            {
                script = Path.Combine(root, "ws_runtime.py");
                verb = action == LifecycleAction.Start ? "start" : "stop";
            }

            var info = new ProcessStartInfo(settings.Python)
            {
                WorkingDirectory = root,
                UseShellExecute = false,
                CreateNoWindow = true,
                RedirectStandardOutput = true,
                RedirectStandardError = true,
            };
            info.ArgumentList.Add("-X");
            info.ArgumentList.Add("utf8");
            info.ArgumentList.Add("-u");
            info.ArgumentList.Add(script);
            info.ArgumentList.Add(verb);
            if (force && action == LifecycleAction.StartDb)
                info.ArgumentList.Add("--force");
            info.Environment["PYTHONIOENCODING"] = "utf-8";
            // ws_runtime → server.ps1 Resolve-CqyhPython prefers this over PATH.
            if (PythonFinder.IsUsable(settings.Python))
                info.Environment["CQYH_PYTHON"] = ConsoleSettings.Normalize(settings.Python);

            Capture("执行 " + Path.GetFileName(script) + " " + verb + "，目录 " + root);
            Process launched;
            lock(activeGate){
                if(Volatile.Read(ref emergency)!=0)throw new InvalidOperationException("正在强制关闭本区，不再启动新的进程。");
                launched=Process.Start(info)??throw new InvalidOperationException("无法启动 Python");
                activePid=launched.Id;activeIdentity=Native.Identity(launched.Id);activeRoot=root;
            }
            using var process = launched;
            using var drain = new CancellationTokenSource();
            var stdout = Pump(process.StandardOutput.BaseStream, "", Capture, drain.Token);
            var stderr = Pump(process.StandardError.BaseStream, "错误：", Capture, drain.Token);
            await process.WaitForExitAsync().ConfigureAwait(false);
            var streams = Task.WhenAll(stdout, stderr);
            if (await Task.WhenAny(streams, Task.Delay(2000)).ConfigureAwait(false) != streams)
            {
                Capture("启动器已退出；后台进程仍持有输出句柄，结束等待输出。请在运行窗口/服务日志查看后续内容，服务进程未被结束。");
                drain.Cancel();
                await Task.WhenAny(streams, Task.Delay(500)).ConfigureAwait(false);
            }
            if (streams.IsCompleted)
            {
                try { await streams.ConfigureAwait(false); }
                catch (OperationCanceledException) when (drain.IsCancellationRequested) { }
            }
            Capture(process.ExitCode == 0 ? verb + " 完成" : verb + " 失败，退出码 " + process.ExitCode);
            if (process.ExitCode != 0 && action == LifecycleAction.StartDb)
                AppendMysqlErrorLog(root, Capture, captured);
            if (process.ExitCode != 0 && action == LifecycleAction.Start)
            {
                var nativeDll = TryParseNativeDllFailure(captured);
                if (nativeDll != null)
                    AppendNativeDllFailureHints(root, nativeDll, Capture);
                else
                    AppendAccountFailureHints(root, captured, Capture, logStart);
            }
            return process.ExitCode;
        }
        finally
        {
            lock(activeGate){activePid=0;activeIdentity=null;activeRoot="";}
            LastLines = captured;
            Current = null;
            Volatile.Write(ref busy, 0);
        }
    }

    static void AppendMysqlErrorLog(string runtimeRoot, Action<string> capture, List<string> captured)
    {
        try
        {
            // Patched control.py already prints THIS-attempt NEW/STALE slices on failure.
            // Avoid appending a second raw tail that reintroduces old ready→SHUTDOWN lines.
            if (captured.Any(l =>
                    l.Contains("mysql-error.log NEW lines this attempt", StringComparison.OrdinalIgnoreCase) ||
                    l.Contains("STALE mysql-error.log", StringComparison.OrdinalIgnoreCase) ||
                    l.Contains("NOT appended by this attempt", StringComparison.OrdinalIgnoreCase)))
            {
                capture("—— 已使用 control.py 的本次 error-log 切片（不再重复粘贴整份旧日志）——");
                return;
            }

            var ini = DbConfig.LoadMysqlIni(new ConsoleSettings { RuntimeRoot = runtimeRoot });
            var path = !string.IsNullOrWhiteSpace(ini?.ErrorLog)
                ? ini!.ErrorLog
                : Path.Combine(runtimeRoot, "logs", "mysql-error.log");
            var launchedPid = MysqlPreflight.ExtractStartedMysqlPid(string.Join('\n', captured));
            var recent = MysqlPreflight.ReadRecentStartupAttempt(path, launchedPid);
            capture("—— 自动附带 MySQL 错误日志 ——");
            capture(path);
            if (string.IsNullOrWhiteSpace(recent))
            {
                capture("本次启动 PID " + (launchedPid?.ToString() ?? "?") + " 未在 error log 中找到对应 starting 行；下面是文件末尾（可能是旧会话，勿直接当成本次原因）：");
                foreach (var line in MysqlPreflight.ReadErrorLogTail(path, 20).Split(new[] { "\r\n", "\n" }, StringSplitOptions.None))
                    capture(line);
                return;
            }
            foreach (var line in recent.Split(new[] { "\r\n", "\n" }, StringSplitOptions.None).TakeLast(60))
                capture(line);
        }
        catch (Exception ex)
        {
            capture("读取 mysql-error.log 失败：" + ex.Message);
        }
    }

    sealed record NativeDllFailure(string ServiceKey, string RelativeBinDir, string DisplayName);

    static readonly (string Key, string RelDir, string Label)[] NativeDllServices =
    [
        ("guardserver", @"bin\_GUARD", "GuardServer"),
        ("certserver", @"bin\certserver", "CertServer"),
        ("gmserver", @"bin\gmserver", "GMServer"),
        ("nameserver", @"bin\nameserver", "NameServer"),
    ];

    static bool LineLooksLikeDllNotFound(string line) =>
        line.Contains("3221225781", StringComparison.Ordinal)
        || line.Contains("-1073741515", StringComparison.Ordinal)
        || line.Contains("0xC0000135", StringComparison.OrdinalIgnoreCase)
        || line.Contains("STATUS_DLL_NOT_FOUND", StringComparison.OrdinalIgnoreCase)
        || line.Contains("缺少运行库/DLL", StringComparison.Ordinal)
        || line.Contains("缺少调试版 MSVC", StringComparison.Ordinal)
        || (line.Contains("缺少 DLL", StringComparison.Ordinal) && line.Contains("运行库", StringComparison.Ordinal));

    static NativeDllFailure? TryParseNativeDllFailure(IEnumerable<string> captured)
    {
        var list = captured as IList<string> ?? captured.ToList();
        for (var i = list.Count - 1; i >= 0; i--)
        {
            var line = list[i];
            if (!LineLooksLikeDllNotFound(line)) continue;
            foreach (var (key, rel, label) in NativeDllServices)
            {
                if (line.Contains(key, StringComparison.OrdinalIgnoreCase))
                    return new NativeDllFailure(key, rel, label);
            }
        }
        return null;
    }

    static void AppendNativeDllFailureHints(string runtimeRoot, NativeDllFailure failure, Action<string> capture)
    {
        var dir = Path.Combine(runtimeRoot, failure.RelativeBinDir.Replace('/', Path.DirectorySeparatorChar));
        capture($"—— {failure.DisplayName}（{failure.ServiceKey}）启动失败：缺少调试版 MSVC CRT（与账号服无关，勿强制结束账号服）——");
        capture($"根因多为 {failure.RelativeBinDir} 缺少 MSVCP140D、VCRUNTIME140D、VCRUNTIME140_1D、ucrtbased、MSVCP140D_ATOMIC_WAIT。");
        capture("云服请整目录覆盖 runtime\\" + failure.RelativeBinDir.Replace('/', '\\') + "（与 release 包一致，勿只拷 exe）。");
        capture("或压缩上传整个 runtime\\bin\\，避免漏子目录。");
        capture("本地补 DLL：Stage-RuntimeDebugDeps.ps1 -RuntimeRoot <runtime>");
        capture("目录：" + dir);
        try
        {
            if (Directory.Exists(dir))
            {
                var names = new[]
                {
                    "MSVCP140D.dll", "MSVCP140D_ATOMIC_WAIT.dll", "VCRUNTIME140D.dll",
                    "VCRUNTIME140_1D.dll", "ucrtbased.dll"
                };
                foreach (var n in names)
                    capture((File.Exists(Path.Combine(dir, n)) ? "[有] " : "[缺] ") + n);
            }
        }
        catch (Exception ex)
        {
            capture("列举 DLL 失败：" + ex.Message);
        }
    }

    static void AppendAccountFailureHints(string runtimeRoot, List<string> captured, Action<string> capture, long logStart)
    {
        try
        {
            var joined = string.Join('\n', captured);
            var stderrPath = Path.Combine(runtimeRoot, "logs", "ws-account-stderr.log");
            var stderrTail = "";
            if (File.Exists(stderrPath))
            {
                using var stream = new FileStream(stderrPath, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);
                stream.Position = Math.Max(stream.Length < logStart ? 0 : logStart, stream.Length - 16384);
                using var reader = new StreamReader(stream);
                stderrTail = reader.ReadToEnd();
            }
            if (stderrTail.Contains("HttpListenerException", StringComparison.Ordinal))
            {
                capture("失败原因：账号服 HTTP 认证后端未能启动，请检查本区后端监听地址和系统 HTTP 服务。");
                capture(stderrTail.Split('\n').First(l => l.Contains("HttpListenerException")));
                return;
            }
            // Prefer the real failure — never paper over ParserError / broken hostfxr with 10049 copy.
            var hasPs1ParseError = ServerPs1Fixer.ScriptHasParseError(runtimeRoot, out var ps1Err);
            if (joined.Contains("ParserError", StringComparison.OrdinalIgnoreCase)
                || joined.Contains("字符串缺少终止符", StringComparison.Ordinal)
                || joined.Contains("缺少终止符", StringComparison.Ordinal)
                || joined.Contains("Unexpected token", StringComparison.OrdinalIgnoreCase)
                || hasPs1ParseError)
            {
                capture("—— server.ps1 脚本错误（优先处理）——");
                capture("启服包装脚本语法/编码异常，不是 ClassAvailability 10049。");
                if (!string.IsNullOrWhiteSpace(ps1Err)) capture("解析：" + ps1Err);
                capture("请更新控制台后重试（会自动重写 UTF-8 BOM 的 server.ps1），或手动检查：");
                capture(Path.Combine(runtimeRoot, "server.ps1"));
                return;
            }

            if (stderrTail.Contains("No frameworks were found", StringComparison.OrdinalIgnoreCase)
                || stderrTail.Contains("Framework:", StringComparison.OrdinalIgnoreCase)
                   && stderrTail.Contains(".NET location:", StringComparison.OrdinalIgnoreCase))
            {
                capture("—— 账号服运行时错误（优先处理）——");
                capture("当前 runtime\\account 仍是残缺框架依赖包（旁路 hostfxr 劫持），不是入口 IP 问题。");
                capture("请一键部署 D:\\AccountServer 自包含包，或覆盖合格的 runtime\\account。");
                capture("—— ws-account-stderr.log ——");
                foreach (var line in stderrTail.Split(new[] { "\r\n", "\n" }, StringSplitOptions.None).TakeLast(30))
                    capture(line);
                return;
            }

            if (stderrTail.Contains("10049", StringComparison.Ordinal)
                || stderrTail.Contains("地址无效", StringComparison.Ordinal))
            {
                capture("—— 账号服启动失败提示 ——");
                capture("根因常见于 ClassAvailability 绑定了不可用的入口 IP（SocketException 10049），与 MySQL 无关。");
                var ep = EndpointConfig.Load(new ConsoleSettings { RuntimeRoot = runtimeRoot });
                var hint = EndpointConfig.BindabilityHint(ep.PublicIp);
                if (hint != null) capture(hint);
                else capture("当前入口 IP " + ep.PublicIp + " 本机可绑定；请仍查看 stderr 是否端口占用或旧进程残留。");
                capture("—— ws-account-stderr.log ——");
                capture(stderrPath);
                foreach (var line in stderrTail.Split(new[] { "\r\n", "\n" }, StringSplitOptions.None))
                    capture(line);
            }
        }
        catch (Exception ex)
        {
            capture("读取账号服失败线索时出错：" + ex.Message);
        }
    }

    async Task Pump(Stream stream, string prefix, Action<string> emit, CancellationToken cancellation)
    {
        var pending = new List<byte>();
        var buffer = new byte[4096];
        int n;
        try
        {
        while ((n = await stream.ReadAsync(buffer.AsMemory(), cancellation).ConfigureAwait(false)) > 0)
        {
            for (int i = 0; i < n; i++)
            {
                if (buffer[i] == (byte)'\n') { Emit(pending, prefix, emit); pending.Clear(); }
                else if (buffer[i] != (byte)'\r') pending.Add(buffer[i]);
            }
        }
        if (pending.Count > 0) Emit(pending, prefix, emit);
        }
        catch (Exception ex) when (cancellation.IsCancellationRequested &&
            ex is OperationCanceledException or ObjectDisposedException or IOException) { }
    }

    static void Emit(List<byte> bytes, string prefix, Action<string> emit)
    {
        var text = LogFiles.Decode(bytes.ToArray(), 0, bytes.Count).TrimEnd();
        if (text.Length > 0) emit(prefix + text);
    }
}

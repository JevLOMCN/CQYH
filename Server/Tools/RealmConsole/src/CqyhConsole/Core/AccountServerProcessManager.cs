using System.Diagnostics;
using System.Text.Json;

namespace CqyhConsole.Core;

/// <summary>Stops only account images owned by this runtime, without waiting on Python lifecycle locks.</summary>
public static class AccountServerProcessManager
{
    public static bool IsOwnedAccountImage(string runtimeRoot, string imagePath)
    {
        if (string.IsNullOrWhiteSpace(runtimeRoot) || string.IsNullOrWhiteSpace(imagePath)) return false;
        try
        {
            var expected = Native.FinalPath(Path.Combine(ConsoleSettings.Normalize(runtimeRoot), "account", "WsAccountServer.exe"));
            return string.Equals(Native.FinalPath(imagePath), expected, StringComparison.OrdinalIgnoreCase);
        }
        catch { return false; }
    }

    public static bool HasListeningPorts(ConsoleSettings settings, out List<(int Port, int Pid)> occupied)
    {
        occupied = new();
        try
        {
            var listeners = Native.TcpListeners();
            foreach (var port in AccountPorts(settings).Distinct())
                if (listeners.TryGetValue(port, out var pid)) occupied.Add((port, pid));
        }
        catch { }
        return occupied.Count > 0;
    }

    static int? RecordedPid(ConsoleSettings settings)
    {
        try
        {
            using var doc = JsonDocument.Parse(File.ReadAllText(Path.Combine(settings.RuntimeRoot, "ws-account-process.json")));
            if (doc.RootElement.TryGetProperty("pid", out var p) && p.TryGetInt32(out var pid) && pid > 0) return pid;
        }
        catch { }
        return null;
    }

    public static bool HasRecordedAccount(ConsoleSettings settings)
    {
        var pid = RecordedPid(settings);
        return pid is int p && Native.Identity(p) is ProcessIdentity id && IsOwnedAccountImage(settings.RuntimeRoot, id.Path);
    }

    public static bool NeedsForceStop(ConsoleSettings settings) =>
        HasRecordedAccount(settings) ||
        (HasListeningPorts(settings, out var ports) && ports.Any(p => p.Pid > 4 &&
            Native.Identity(p.Pid) is ProcessIdentity id && IsOwnedAccountImage(settings.RuntimeRoot, id.Path)));

    // Force-close must not wait for ws_runtime.py: that command may hold the
    // lifecycle lock or inherit open stdout handles. Normal game shutdown remains
    // exclusively in LifecycleRunner/Guard; this emergency action touches account only.
    public static (bool Ok, string Message) ForceStop(ConsoleSettings settings, bool useScript = true) => ForceStopNative(settings);

    public static (bool Ok, string Message) ForceStopNative(ConsoleSettings settings)
    {
        var seeds = new HashSet<int>();
        if (RecordedPid(settings) is int recorded) seeds.Add(recorded);
        HasListeningPorts(settings, out var occupied);
        foreach (var (_, pid) in occupied) seeds.Add(pid);
        foreach (var process in Process.GetProcessesByName("WsAccountServer"))
        {
            using (process) { seeds.Add(process.Id); }
        }
        var targets = new Dictionary<int, ProcessIdentity>();
        foreach (var pid in seeds)
            if (Native.Identity(pid) is ProcessIdentity identity && IsOwnedAccountImage(settings.RuntimeRoot, identity.Path))
                targets[pid] = identity;
        var failures = new List<string>();
        foreach (var (pid, expected) in targets)
        {
            try
            {
                using var process = Process.GetProcessById(pid);
                _ = process.Handle;
                if (Native.Identity(pid) is not ProcessIdentity actual || actual != expected) continue;
                process.Kill(entireProcessTree: true);
                if (!process.WaitForExit(3000)) failures.Add("PID " + pid + " 未在3秒内退出");
            }
            catch (ArgumentException) { }
            catch (InvalidOperationException) { }
            catch (Exception ex) { failures.Add("PID " + pid + "：" + ex.Message); }
        }
        HasListeningPorts(settings, out var remaining);
        if (remaining.Count > 0)
        {
            var details = remaining.Select(x => x.Port + "→PID " + x.Pid);
            return (false, "账号端口仍有占用：" + string.Join(", ", details) +
                "。只结束映像精确属于本区 runtime/account 的账号进程；其他进程未结束。" +
                (failures.Count > 0 ? " " + string.Join("；", failures) : ""));
        }
        if (failures.Count > 0) return (false, string.Join("；", failures));
        TryClearRecord(Path.Combine(settings.RuntimeRoot, "ws-account-process.json"));
        return (true, targets.Count == 0 ? "本区账号服已停止，没有残留进程。" :
            "本区账号服已结束（PID " + string.Join(", ", targets.Keys) + "），游戏和MySQL未操作。");
    }

    static IEnumerable<int> AccountPorts(ConsoleSettings settings)
    {
        var ep = EndpointConfig.Load(settings);
        yield return ep.AccountPort;
        yield return ep.BackendPort;
        var layout = RuntimeLayout.Load(settings);
        if (layout is { AliasPort: > 0 }) yield return layout.AliasPort;
        yield return ep.WsPort + 1;
    }

    static void TryClearRecord(string path)
    {
        try { if (File.Exists(path)) File.Delete(path); } catch { }
    }
}

using System.Diagnostics;

namespace Wushuang.Launcher;

// Keep each session independent of the WinForms message pump for its whole
// lifetime. Only status markers and numeric display events are relevant; never retain account text,
// IPs or arbitrary process output in memory for a long-running game.
internal static class GameSessionOutput
{
    public static Task ObserveAsync(StreamReader stdout, StreamReader stderr, TaskCompletionSource ready, LaunchStatus? status = null)
    {
        var ui=SynchronizationContext.Current as WindowsFormsSynchronizationContext;
        var a = Task.Run(() => DrainAsync(stdout, false, ready, status, ui));
        var b = Task.Run(() => DrainAsync(stderr, true, ready, status));
        return FinishAsync(a, b, ready);
    }

    private static async Task<LaunchIssue> DrainAsync(StreamReader reader, bool error, TaskCompletionSource ready, LaunchStatus? status, SynchronizationContext? ui=null)
    {
        using (reader)
        {
            var issue = LaunchIssue.Unknown;
            while (await reader.ReadLineAsync().ConfigureAwait(false) is string line)
            {
                if (ready.Task.IsCompleted) {
                    if(ui!=null && line.Length<=80 && line.StartsWith("CQYH.CUT ",StringComparison.Ordinal)){
                        var parts=line.Split(' ');
                        if(parts.Length==8 && (parts[7]=="0" || parts[7]=="1") && int.TryParse(parts[1],out int pid) && pid>0 &&
                            uint.TryParse(parts[2],out uint target) && int.TryParse(parts[3],out int amount) &&
                            int.TryParse(parts[4],out int x) && int.TryParse(parts[5],out int y) &&
                            int.TryParse(parts[6],out int axis))
                            CutNumbers.Queue(ui,pid,target,amount,x,y,axis,parts[7]=="1");
                    }
                    continue;
                }
                if (error && issue != LaunchIssue.Refused)
                {
                    var parsed = LaunchStatus.Classify(line);
                    if (parsed != LaunchIssue.Unknown) issue = parsed;
                }
                if (!error && status != null && line.StartsWith("账号认证通过", StringComparison.Ordinal))
                    status.Step = LaunchStep.Profile;
                if (!error && line.StartsWith("游戏进程已启动 PID=", StringComparison.Ordinal))
                    ready.TrySetResult();
            }
            return issue;
        }
    }

    private static async Task FinishAsync(Task<LaunchIssue> stdout, Task<LaunchIssue> stderr, TaskCompletionSource ready)
    {
        try
        {
            var results = await Task.WhenAll(stdout, stderr).ConfigureAwait(false);
            if (!ready.Task.IsCompleted)
                ready.TrySetException(results[1] == LaunchIssue.Refused ? new RealmLoginRejectedException() :
                    new SessionFailure(results[1]));
        }
        catch (Exception)
        {
            if (!ready.Task.IsCompleted)
                ready.TrySetException(new SessionFailure(LaunchIssue.Lost));
        }
    }

    // Only a failed startup retains ownership here. A successful hand-off is
    // watched and disposed once by MainForm.MonitorGameAsync.
    public static async Task ReleaseFailedAsync(Process process, Task output)
    {
        try { await output.ConfigureAwait(false); }
        finally { process.Dispose(); }
    }
}

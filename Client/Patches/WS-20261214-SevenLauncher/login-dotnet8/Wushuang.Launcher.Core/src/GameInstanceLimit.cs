using System.Diagnostics;

namespace Wushuang.Launcher.Core;

public sealed class GameInstanceLimit(IReadOnlyList<string> processNames, string mutexName)
{
    public const int MaximumGames = 2;
    public const string LimitMessage = "最多只能登录两个账号，请先退出一个游戏窗口。";

    public static GameInstanceLimit Default { get; } = new(
        ["MMOGame-Win64-Shipping", "MMOGame-Win32-Shipping", "MMOGame"],
        @"Local\Wushuang.Launcher.GameStartLimit");

    public int CountRunning()
    {
        var count = 0;
        foreach (var name in processNames)
        {
            var procs = Process.GetProcessesByName(name);
            count += procs.Length;
            foreach (var p in procs)
                p.Dispose();
        }
        return count;
    }

    public void EnsureCanStart()
    {
        if (CountRunning() >= MaximumGames)
            throw new InvalidOperationException(LimitMessage);
    }

    public Process Start(ProcessStartInfo startInfo)
    {
        using var mutex = new Mutex(false, mutexName);
        bool acquired;
        try { acquired = mutex.WaitOne(0); }
        catch (AbandonedMutexException) { acquired = true; }

        if (!acquired)
            throw new InvalidOperationException("另一个登录器正在启动游戏，请稍后重试。");

        try
        {
            EnsureCanStart();
            return Process.Start(startInfo) ?? throw new IOException("未取得游戏进程。");
        }
        finally
        {
            mutex.ReleaseMutex();
        }
    }
}

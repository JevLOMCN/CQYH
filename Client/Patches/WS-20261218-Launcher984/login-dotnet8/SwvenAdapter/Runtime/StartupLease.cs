using System.Diagnostics;

// Serialize ONLY startup: the version-specific native hook connects to loopback8701.
// Each bridge stops listening on accept; its established socket and account stay private.
sealed class StartupLease : IDisposable
{
    FileStream? gate;
    readonly object sync = new();
    string? ini; byte[]? before, expected;
    public StartupLease(string directory)
    {
        Directory.CreateDirectory(directory);
        try { gate = new FileStream(Path.Combine(directory,"swven-game-start.lock"), FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.None); }
        catch (IOException) { throw new InvalidOperationException("另一个游戏窗口正在启动，请等它进入选角后再启动第二个账号。"); }
        try { EnsureCapacity(); } catch { Dispose(); throw; }
    }
    public static void EnsureCapacity()
    {
        int count=0;
        foreach(var name in new[]{"MMOGame-Win64-Shipping","MMOGame-Win32-Shipping","MMOGame"})
            foreach(var p in Process.GetProcessesByName(name)) { using(p) { count++; } }
        ValidateCount(count);
    }
    internal static void ValidateCount(int count)
    {
        if(count>=2) throw new InvalidOperationException("最多只能登录两个账号，请先退出一个游戏窗口。");
    }
    public void WriteEntry(string path, byte[] original, byte[] candidate)
    {
        lock(sync) {
            if(gate is null) throw new InvalidOperationException("Startup lease ended");
            if(!File.ReadAllBytes(path).AsSpan().SequenceEqual(original)) throw new IOException("客户端入口配置已变化，请稍后重试。");
            ini=path; before=original; expected=candidate;
            File.WriteAllBytes(path,candidate);
        }
    }
    // Entry is shared by both windows. Release the login settings/mutex immediately,
    // but keep the list's customer links available for menu clicks after login.
    public void Connected(byte[] menuIni)
    {
        lock(sync) {
            if(gate is null) return;
            before=menuIni;
            Dispose();
        }
    }
    public void Dispose()
    {
        lock(sync) {
            if(gate is null) return;
            try {
                if(ini is not null && File.Exists(ini) && File.ReadAllBytes(ini).AsSpan().SequenceEqual(expected))
                    File.WriteAllBytes(ini,before!);
            } finally { gate.Dispose(); gate=null; }
        }
    }
}

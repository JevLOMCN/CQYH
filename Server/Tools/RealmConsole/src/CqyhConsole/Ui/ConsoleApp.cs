using CqyhConsole.Core;

namespace CqyhConsole.Ui;

/// <summary>State shared by all pages: latest snapshot, lifecycle runner and the start/stop log.</summary>
public sealed class ConsoleApp
{
    readonly List<string> runLog = new();
    readonly object gate = new();

    public ConsoleApp(ConsoleSettings settings)
    {
        Settings = settings;
        Runner = new LifecycleRunner(settings);
        Runner.Line += AppendRun;
    }

    public ConsoleSettings Settings { get; }
    public LifecycleRunner Runner { get; }
    public RuntimeSnapshot? Snapshot { get; private set; }

    public event Action? SnapshotChanged;
    public event Action<string>? RunLogAppended;
    public event Action? RefreshRequested;

    public IReadOnlyList<string> RunLog { get { lock (gate) return runLog.ToArray(); } }

    public void SetSnapshot(RuntimeSnapshot snapshot)
    {
        Snapshot = snapshot;
        SnapshotChanged?.Invoke();
    }

    public void RequestRefresh() => RefreshRequested?.Invoke();

    public void RetargetRuntime(string runtimeRoot)
    {
        Settings.PointRuntime(runtimeRoot);
        Snapshot = null;
        RequestRefresh();
    }

    public void AppendRun(string text)
    {
        var line = DateTime.Now.ToString("HH:mm:ss") + "  " + text;
        lock (gate)
        {
            runLog.Add(line);
            if (runLog.Count > 5000) runLog.RemoveRange(0, 1000);
        }
        try
        {
            var dir = Path.Combine(AppContext.BaseDirectory, "logs");
            Directory.CreateDirectory(dir);
            File.AppendAllText(Path.Combine(dir, "开关-" + DateTime.Now.ToString("yyyyMMdd") + ".log"), line + Environment.NewLine);
        }
        catch (IOException) { }
        catch (UnauthorizedAccessException) { }
        RunLogAppended?.Invoke(line);
    }
}

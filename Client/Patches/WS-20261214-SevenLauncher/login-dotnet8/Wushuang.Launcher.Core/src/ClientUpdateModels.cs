namespace Wushuang.Launcher.Core;

public enum ClientUpdatePhase
{
    Checking,
    Downloading,
    Verifying,
    Extracting,
    Installing,
    Completed
}

public sealed class ClientUpdateProgress(
    ClientUpdatePhase phase,
    string fileName,
    int fileIndex,
    int fileCount,
    long bytesReceived,
    long? totalBytes = null,
    double bytesPerSecond = 0,
    double percent = 0)
{
    public ClientUpdatePhase Phase { get; } = phase;
    public string FileName { get; } = fileName;
    public int FileIndex { get; } = fileIndex;
    public int FileCount { get; } = fileCount;
    public long BytesReceived { get; } = bytesReceived;
    public long? TotalBytes { get; } = totalBytes;
    public double BytesPerSecond { get; } = bytesPerSecond;
    public double Percent { get; } = percent;
}

public sealed class PlannedClientUpdate(ClientUpdateFile file, string target, string? originalMd5)
{
    public ClientUpdateFile File { get; } = file;
    public string Target { get; } = target;
    public string? OriginalMd5 { get; } = originalMd5;
}

public sealed class ClientUpdatePlan(string clientRoot, IReadOnlyList<PlannedClientUpdate> files, int checkedFiles)
{
    public string ClientRoot { get; } = clientRoot;
    public IReadOnlyList<PlannedClientUpdate> Files { get; } = files;
    public int CheckedFiles { get; } = checkedFiles;
}

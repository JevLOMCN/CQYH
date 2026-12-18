namespace Wushuang.Launcher.Core;

public sealed class ServerListResult(IReadOnlyList<GameServer> servers, string? accountServer)
{
    public IReadOnlyList<GameServer> Servers { get; } = servers;
    public string? AccountServer { get; } = accountServer;
    public IReadOnlyList<ClientUpdateFile> Updates { get; init; } = Array.Empty<ClientUpdateFile>();
    public IReadOnlyDictionary<string, string> Links { get; init; } =
        new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
}

namespace Wushuang.Launcher.Core;

public sealed class ServerEndpoint(string host, int port) : IEquatable<ServerEndpoint>
{
    public string Host { get; } = host;
    public int Port { get; } = port;

    public static ServerEndpoint Parse(string value)
    {
        if (!Uri.TryCreate("tcp://" + value.Trim(), UriKind.Absolute, out var uri)
            || string.IsNullOrEmpty(uri.Host)
            || uri.Port is < 1 or > 65535
            || uri.AbsolutePath != "/"
            || uri.UserInfo.Length != 0
            || uri.Query.Length != 0
            || uri.Fragment.Length != 0)
        {
            throw new FormatException($"服务器地址格式错误：{value}，应为 主机:端口。");
        }

        return new ServerEndpoint(uri.Host.Trim('[', ']'), uri.Port);
    }

    public override string ToString() =>
        Host.Contains(':') ? $"[{Host}]:{Port}" : $"{Host}:{Port}";

    public bool Equals(ServerEndpoint? other) =>
        other is not null && Host == other.Host && Port == other.Port;

    public override bool Equals(object? obj) => Equals(obj as ServerEndpoint);
    public override int GetHashCode() => HashCode.Combine(Host, Port);
}

using System.Buffers.Binary;
using System.Net.Sockets;

namespace Wushuang.Launcher.Core;

public enum ServerAvailability { Offline, Reachable, Initializing, Ready, Maintenance }
public sealed record ServerStatusResult(ServerAvailability Availability, uint ActiveSessions = 0)
{
    public bool CanLogin => Availability == ServerAvailability.Ready;
    public string Label => Availability switch
    {
        ServerAvailability.Ready => "正常",
        ServerAvailability.Initializing => "初始化",
        ServerAvailability.Maintenance => "维护",
        ServerAvailability.Reachable => "状态未知",
        _ => "离线"
    };
    public string Description => Availability switch
    {
        ServerAvailability.Ready => "区服已就绪，可以登录。",
        ServerAvailability.Initializing => "区服正在初始化，请稍后刷新。",
        ServerAvailability.Maintenance => "区服维护中，暂不开放登录。",
        ServerAvailability.Reachable => "已连接区服，但未取得有效状态回复，请检查服务端版本。",
        _ => "无法连接区服，请检查服务端和网络。"
    };
}

public static class ServerStatusProbe
{
    public const ushort RequestId = 1013;
    public const ushort ReplyId = 1014;
    public static ServerEndpoint GetEndpoint(ServerEndpoint gameEndpoint) => gameEndpoint;
    public static async Task<ServerStatusResult> ProbeAsync(ServerEndpoint gameEndpoint, TimeSpan timeout, CancellationToken ct)
    {
        ArgumentNullException.ThrowIfNull(gameEndpoint);
        using var linked = CancellationTokenSource.CreateLinkedTokenSource(ct);
        linked.CancelAfter(timeout);
        using var client = new TcpClient { NoDelay = true };
        var connected = false;
        try
        {
            await client.ConnectAsync(gameEndpoint.Host, gameEndpoint.Port, linked.Token).ConfigureAwait(false);
            connected = true;
            var request = new byte[2]; BinaryPrimitives.WriteUInt16LittleEndian(request, RequestId);
            var stream = client.GetStream();
            await stream.WriteAsync(request, linked.Token).ConfigureAwait(false);
            var reply = new byte[8]; await stream.ReadExactlyAsync(reply, linked.Token).ConfigureAwait(false);
            return ParseReply(reply);
        }
        catch (Exception ex) when (ex is SocketException or IOException or OperationCanceledException)
        {
            ct.ThrowIfCancellationRequested();
            return new(connected ? ServerAvailability.Reachable : ServerAvailability.Offline);
        }
    }
    public static ServerStatusResult ParseReply(ReadOnlySpan<byte> reply)
    {
        if (reply.Length != 8 || BinaryPrimitives.ReadUInt16LittleEndian(reply) != ReplyId || reply[2] != 1)
            return new(ServerAvailability.Reachable);
        var state = reply[3] switch
        {
            0 => ServerAvailability.Initializing,
            1 => ServerAvailability.Ready,
            2 => ServerAvailability.Maintenance,
            _ => ServerAvailability.Reachable
        };
        return new(state, BinaryPrimitives.ReadUInt32LittleEndian(reply[4..]));
    }
}

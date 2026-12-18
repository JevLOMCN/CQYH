using System.Buffers.Binary;
using System.Net.Sockets;

namespace Wushuang.Launcher.Core;

public sealed class AccountSession(Action<string> log) : IAsyncDisposable
{
    private readonly TcpClient _client = new() { NoDelay = true };
    private readonly CancellationTokenSource _lifetime = new();
    private readonly SemaphoreSlim _writeLock = new(1, 1);
    private Task? _keepAliveTask;
    private Task? _watchTask;

    public string InvitationCode { get; private set; } = "";

    public async Task<string> LoginAndGetTicketAsync(
        ServerEndpoint accountServer,
        GameServer server,
        string account,
        string password,
        string uuid,
        TimeSpan timeout,
        CancellationToken ct)
    {
        ValidateCredentials(account, password);
        using var linked = CancellationTokenSource.CreateLinkedTokenSource(ct, _lifetime.Token);
        linked.CancelAfter(timeout);

        log("正在连接账号服务器 …");
        await _client.ConnectAsync(accountServer.Host, accountServer.Port, linked.Token).ConfigureAwait(false);
        await WriteAsync(AccountProtocol.Encode(AccountProtocol.Login, $"{account}/{password}/{uuid}"), linked.Token)
            .ConfigureAwait(false);
        log("已发送账号认证请求。");

        InvitationCode = (await ExpectAsync([AccountProtocol.Login, (ushort)1294], linked.Token).ConfigureAwait(false)).Text;
        if (InvitationCode.Any(static c => char.IsControl(c) && c is not ('\t')))
            InvitationCode = new string(InvitationCode.Where(static c => !char.IsControl(c) || c == '\t').ToArray()).Trim();
        log("账号认证通过，正在申请游戏票据 …");

        linked.CancelAfter(timeout);
        var ticketEndpoint = server.TicketEndpoint;
        await WriteAsync(AccountProtocol.Encode(AccountProtocol.Ticket, $"{ticketEndpoint}/0/0"), linked.Token)
            .ConfigureAwait(false);
        log($"已请求游戏票据（{ticketEndpoint}）…");
        string ticket;
        try
        {
            ticket = (await ExpectAsync([AccountProtocol.Ticket], linked.Token).ConfigureAwait(false)).Text;
        }
        catch (Exception ex)
        {
            log("账号服票据失败，将使用占位票据启动：" + ex.Message);
            return "";
        }

        if (string.IsNullOrWhiteSpace(ticket) || ticket.Any(static c => char.IsControl(c) && c is not ('\t')))
        {
            log("账号服未返回有效票据，将使用占位票据 TESTLOCAL。");
            return "";
        }

        log("已取得游戏票据。");
        _keepAliveTask = KeepAliveLoopAsync(_lifetime.Token);
        _watchTask = WatchLoopAsync(_lifetime.Token);
        return ticket;
    }

    public static void ValidateCredentials(string account, string password)
    {
        if (string.IsNullOrWhiteSpace(account) || password.Length == 0)
            throw new ArgumentException("请输入账号和密码。");
        if (account.Length > 128 || password.Length > 128 || (account + password).IndexOfAny(['/', '\0', '\r', '\n']) >= 0)
            throw new ArgumentException("账号、密码最长 128 字符，且不能包含 /、换行或空字符。");
    }

    private async Task<AccountPacket> ExpectAsync(ushort[] expected, CancellationToken ct)
    {
        for (var i = 0; i < 64; i++)
        {
            var packet = await AccountProtocol.ReadAsync(_client.GetStream(), ct).ConfigureAwait(false);
            if (packet.Id is 1281 or 1283 or 1285 or 1287 or 1293)
                throw new InvalidOperationException("账号服务器拒绝请求：" + packet.Text);
            if (packet.Id == 1291)
                throw new InvalidOperationException($"账号服务器错误码：{BinaryPrimitives.ReadInt32LittleEndian(packet.Payload)}。");
            if (packet.Id == 1290)
                throw new InvalidOperationException("服务器要求实名认证，当前基础版尚未提供实名认证界面。");
            if (packet.Id == 1288)
                throw new InvalidOperationException("账号会话已被服务器注销。");
            if (expected.Contains(packet.Id))
                return packet;
        }

        throw new InvalidDataException("账号服务器返回过多无关消息。");
    }

    private async Task WriteAsync(byte[] data, CancellationToken ct)
    {
        await _writeLock.WaitAsync(ct).ConfigureAwait(false);
        try
        {
            await _client.GetStream().WriteAsync(data, ct).ConfigureAwait(false);
        }
        finally
        {
            _writeLock.Release();
        }
    }

    private async Task KeepAliveLoopAsync(CancellationToken ct)
    {
        try
        {
            using var timer = new PeriodicTimer(TimeSpan.FromSeconds(5));
            while (await timer.WaitForNextTickAsync(ct).ConfigureAwait(false))
            {
                // ushort KeepAlive = 1296 => little-endian bytes 0x10, 0x05
                await WriteAsync([0x10, 0x05], ct).ConfigureAwait(false);
            }
        }
        catch (OperationCanceledException)
        {
        }
        catch (Exception ex)
        {
            log("账号心跳已停止：" + ex.Message);
            _lifetime.Cancel();
        }
    }

    private async Task WatchLoopAsync(CancellationToken ct)
    {
        try
        {
            while (!ct.IsCancellationRequested)
            {
                if ((await AccountProtocol.ReadAsync(_client.GetStream(), ct).ConfigureAwait(false)).Id == 1288)
                    throw new IOException("账号会话已注销。");
            }
        }
        catch (OperationCanceledException)
        {
        }
        catch (Exception ex)
        {
            log("账号连接已关闭：" + ex.Message);
            _lifetime.Cancel();
        }
    }

    public async ValueTask DisposeAsync()
    {
        _lifetime.Cancel();
        _client.Dispose();
        if (_keepAliveTask is not null) await _keepAliveTask.ConfigureAwait(false);
        if (_watchTask is not null) await _watchTask.ConfigureAwait(false);
        _writeLock.Dispose();
        _lifetime.Dispose();
    }
}

using System.Net.Sockets;

namespace Wushuang.Launcher.Core;

public sealed class AccountRegistrationService
{
    public async Task RegisterAsync(
        ServerEndpoint accountServer,
        RegistrationRequest request,
        TimeSpan timeout,
        CancellationToken cancellationToken)
    {
        var payload = request.ToPayload();
        using var linked = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);
        linked.CancelAfter(timeout);

        using var client = new TcpClient { NoDelay = true };
        await client.ConnectAsync(accountServer.Host, accountServer.Port, linked.Token).ConfigureAwait(false);
        var stream = client.GetStream();
        await stream.WriteAsync(AccountProtocol.Encode(1282, payload), linked.Token).ConfigureAwait(false);

        for (var i = 0; i < 16; i++)
        {
            var packet = await AccountProtocol.ReadAsync(stream, linked.Token).ConfigureAwait(false);
            if (packet.Id == 1282)
                return;
            if (packet.Id == 1283)
                throw new InvalidOperationException(packet.Text);
            if (packet.Id == 1291)
                throw new InvalidOperationException("账号服务器拒绝注册，请检查区服和账号设置。");
        }

        throw new InvalidDataException("账号服务器未返回注册结果。");
    }
}

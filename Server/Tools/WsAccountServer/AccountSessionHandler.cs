using System.Net.Sockets;
using System.Security.Cryptography;
using System.Text.RegularExpressions;
using Microsoft.Extensions.Logging;
namespace AccountServer;

public sealed class AccountSessionHandler(TcpClient client, ServerCatalog catalog, WsTicketStore tickets,
    ILogger logger, Func<Realm, IAccountRepository>? repositories = null)
{
    private readonly Func<Realm, IAccountRepository> _repositories = repositories ?? (realm => new AccountRepository(realm.ConnectionString));
    public async Task RunAsync(CancellationToken stop)
    {
        using var owned = client;
        using var idle = CancellationTokenSource.CreateLinkedTokenSource(stop);
        var session = Convert.ToHexString(RandomNumberGenerator.GetBytes(16));
        string user = "";
        HashSet<string> authorized = [];
        try
        {
            var stream = client.GetStream();
            while (!stop.IsCancellationRequested)
            {
                idle.CancelAfter(TimeSpan.FromSeconds(user.Length == 0 ? 30 : 60));
                var (id, payload) = await Protocol.ReadAsync(stream, idle.Token);
                if (id == Protocol.KeepAlive) continue;
                if (id == Protocol.Register)
                {
                    if (user.Length != 0) { await Reject(Protocol.RegisterFail, "请使用独立注册连接"); return; }
                    await Register(stream, payload, idle.Token);
                    return;
                }
                if (id == Protocol.Login)
                {
                    tickets.RevokeLauncher(session);
                    authorized.Clear(); user = "";
                    var fields = Protocol.PayloadText(payload).Split('/');
                    if (fields.Length != 3 || !ValidUser(fields[0]) || fields[1].Length is < 1 or > 128
                        || fields.Any(s => s.Any(char.IsControl)))
                    { await Reject(Protocol.LoginFail, "账号或密码错误"); return; }
                    var candidate = fields[0].Trim().ToLowerInvariant();
                    // Login has no realm field. Keep only realms where these credentials actually match;
                    // do not retain the password for the later ticket request.
                    foreach (var realm in catalog.Realms.Where(r => r.Enabled))
                        if (await _repositories(realm).ValidateAsync(candidate, fields[1], idle.Token)) authorized.Add(realm.Id);
                    if (authorized.Count == 0) { await Reject(Protocol.LoginFail, "账号或密码错误"); return; }
                    user = candidate;
                    await stream.WriteAsync(Protocol.EncodeText(Protocol.Login, ""), idle.Token);
                    logger.LogInformation("Launcher authentication completed ({RealmCount} eligible realms)", authorized.Count);
                    continue;
                }
                if (id == Protocol.Ticket)
                {
                    var fields = Protocol.PayloadText(payload).Split('/');
                    var realm = fields.Length == 3 ? catalog.FindWs(fields[0]) : null;
                    if (user.Length == 0 || realm is null || !authorized.Contains(realm.Id))
                    { await Reject(Protocol.TicketFail, "所选区服不可用或认证未通过"); continue; }
                    var token = tickets.Issue(user, realm.Id, session);
                    await stream.WriteAsync(Protocol.EncodeText(Protocol.Ticket, token), idle.Token);
                    logger.LogInformation("Launcher ticket issued for realm {Realm}", realm.Id);
                    continue;
                }
                await Reject(Protocol.LoginFail, "不支持的账号请求"); return;
            }
            async Task Reject(ushort id, string reason) => await stream.WriteAsync(Protocol.EncodeText(id, reason), idle.Token);
        }
        catch (Exception ex) when (ex is IOException or OperationCanceledException or SocketException or InvalidDataException) { }
        catch (Exception ex) { logger.LogWarning("Account request failed ({Type})", ex.GetType().Name); }
        finally { tickets.RevokeLauncher(session); }
    }
    private static bool ValidUser(string user) => Regex.IsMatch(user.Trim(), "^[a-zA-Z0-9_]{1,32}$");
    private async Task Register(NetworkStream stream, byte[] payload, CancellationToken ct)
    {
        try
        {
            var p = Protocol.PayloadText(payload).Split('/');
            if (p.Length != 8 || !Regex.IsMatch(p[0].Trim().ToLowerInvariant(), "^[a-z][a-z0-9_]{5,11}$")
                || p[1].Length is < 6 or > 18 || p[2].Length is < 2 or > 18 || p[3].Length is < 2 or > 18
                || p[4].Length > 64 || p[1].Any(c => c < '!' || c > '~') || p.Any(s => s.Any(char.IsControl)))
                throw new ArgumentException("注册信息格式无效");
            var realm = catalog.FindWs(p[7]) ?? catalog.Find(p[7]) ?? throw new ArgumentException("所选区服未开放");
            var repo = _repositories(realm); var name = p[0].Trim().ToLowerInvariant();
            if (await repo.ExistsAsync(name, ct)) throw new ArgumentException("账号已存在");
            await repo.RegisterAsync(name, p[1], p[2], p[3], p[4], p[5], ct);
            await stream.WriteAsync(Protocol.EncodeFixed(Protocol.Register), ct);
        }
        catch (ArgumentException ex) { await stream.WriteAsync(Protocol.EncodeText(Protocol.RegisterFail, ex.Message), ct); }
    }
}

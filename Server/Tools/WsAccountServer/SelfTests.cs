using System.Buffers.Binary;
using System.Net;
using System.Net.Sockets;
using Microsoft.Extensions.Configuration;
using Microsoft.Extensions.Logging.Abstractions;
namespace AccountServer;

internal static class SelfTests
{
    private const string TestKey = "local-test-key-not-a-production-secret-123456";
    private sealed class Clock : TimeProvider
    {
        public DateTimeOffset Now = DateTimeOffset.Parse("2026-01-01T00:00:00Z");
        public override DateTimeOffset GetUtcNow() => Now;
    }
    private sealed class Repository : IAccountRepository
    {
        public Task<bool> ValidateAsync(string userName, string password, CancellationToken ct)
            => Task.FromResult(userName == "alice" && password == "correct-test-password");
        public Task<bool> ExistsAsync(string userName, CancellationToken ct) => Task.FromResult(userName == "alice");
        public Task RegisterAsync(string userName, string password, string question, string answer, string invite, string qq, CancellationToken ct)
            => Task.CompletedTask;
    }
    private static void Check(bool ok, string name) { if (!ok) throw new Exception("FAIL: " + name); Console.WriteLine("PASS: " + name); }
    private static ServerCatalog Catalog()
    {
        var values = new Dictionary<string, string?>();
        for (var i = 0; i < 2; i++)
        {
            var prefix = $"Servers:{i}:";
            values[prefix + "Id"] = "realm" + i;
            values[prefix + "Endpoint"] = "127.0.0.1:" + (8701 + i);
            values[prefix + "WsEndpoint"] = "127.0.0.1:" + (18701 + i);
            values[prefix + "ConnectionString"] = "unused-test-repository";
            values[prefix + "BackendKey"] = TestKey;
            values[prefix + "AreaId"] = "1";
            values[prefix + "GroupId"] = (i + 1).ToString();
        }
        return new ServerCatalog(new ConfigurationBuilder().AddInMemoryCollection(values).Build());
    }
    private static async Task<(ushort Id, string Text)> ReadReply(NetworkStream stream, CancellationToken ct)
    {
        var header = new byte[4]; await stream.ReadExactlyAsync(header.AsMemory(0, 2), ct);
        var id = BinaryPrimitives.ReadUInt16LittleEndian(header);
        if (id == Protocol.Register) return (id, "");
        await stream.ReadExactlyAsync(header.AsMemory(2, 2), ct);
        var size = BinaryPrimitives.ReadUInt16LittleEndian(header.AsSpan(2));
        if (size < 4) throw new InvalidDataException();
        var body = new byte[size - 4]; await stream.ReadExactlyAsync(body, ct);
        return (id, Protocol.PayloadText(body));
    }
    public static async Task RunAsync()
    {
        var clock = new Clock(); var store = new WsTicketStore(TimeSpan.FromSeconds(300), clock);
        var token = store.Issue("alice", "realm0", "launcher-a");
        Check(token.Length == 32 && token.All(Uri.IsHexDigit), "ticket fits 38-byte client field");
        Check(!store.TryConsume(token, "realm1", "gt-1", out _), "wrong realm rejected without consuming");
        Check(store.TryConsume(token, "realm0", "gt-1", out var user) && user == "alice", "successful single consumption resolves username");
        Check(!store.TryConsume(token, "realm0", "gt-1", out _), "replay rejected");
        token = store.Issue("alice", "realm0", "launcher-a"); clock.Now = clock.Now.AddSeconds(301);
        Check(!store.TryConsume(token, "realm0", "gt-2", out _), "expired ticket rejected");
        token = store.Issue("alice", "realm0", "launcher-a"); store.RevokeLauncher("launcher-a");
        Check(!store.TryConsume(token, "realm0", "gt-2", out _), "disconnected launcher revokes pending tickets");
        token = store.Issue("alice", "realm0", "launcher-b");
        var wins = 0;
        Parallel.For(0, 32, index => { if (store.TryConsume(token, "realm0", "parallel-gt", out _)) Interlocked.Increment(ref wins); });
        Check(wins == 1, "concurrent consumption has exactly one winner");

        var catalog = Catalog();
        using var ct = new CancellationTokenSource(TimeSpan.FromSeconds(20));
        using var listener = new TcpListener(IPAddress.Loopback, 0); listener.Start();
        var endpoint = (IPEndPoint)listener.LocalEndpoint;
        async Task RunClient(bool valid)
        {
            using var client = new TcpClient();
            var connect = client.ConnectAsync(endpoint.Address, endpoint.Port, ct.Token);
            var accepted = await listener.AcceptTcpClientAsync(ct.Token);
            var handler = new AccountSessionHandler(accepted, catalog, store, NullLogger.Instance, _ => new Repository()).RunAsync(ct.Token);
            await connect;
            var stream = client.GetStream();
            await stream.WriteAsync(Protocol.EncodeText(Protocol.Login, "Alice/" + (valid ? "correct-test-password" : "wrong") + "/"), ct.Token);
            var reply = await ReadReply(stream, ct.Token);
            if (valid)
            {
                Check(reply.Id == Protocol.Login, "TCP 1280 correct credentials accepted");
                await stream.WriteAsync(Protocol.EncodeText(Protocol.Ticket, "127.0.0.1:8701/0/0"), ct.Token);
                Check((await ReadReply(stream, ct.Token)).Id == Protocol.TicketFail, "native balance endpoint cannot issue WS ticket");
                await stream.WriteAsync(Protocol.EncodeFixed(Protocol.KeepAlive), ct.Token);
                await stream.WriteAsync(Protocol.EncodeText(Protocol.Ticket, "127.0.0.1:18701/0/0"), ct.Token);
                reply = await ReadReply(stream, ct.Token);
                Check(reply.Id == Protocol.Ticket && reply.Text.Length == 32, "TCP 1286 emits WS ticket after keepalive");
                Check(store.TryConsume(reply.Text, "realm0", "gt-roundtrip", out user) && user == "alice", "launcher to game ticket roundtrip");
            }
            else Check(reply.Id == Protocol.LoginFail, "TCP wrong credentials rejected");
            client.Close(); await handler;
        }
        await RunClient(false); await RunClient(true); listener.Stop();

        using var portProbe = new TcpListener(IPAddress.Loopback, 0); portProbe.Start();
        var port = ((IPEndPoint)portProbe.LocalEndpoint).Port; portProbe.Stop();
        var prefix = $"http://127.0.0.1:{port}/";
        var native = new TicketStore(TimeSpan.FromSeconds(300));
        using var apiStop = new CancellationTokenSource();
        var api = new BackendApi(catalog, native, store, NullLogger.Instance).RunAsync(prefix, apiStop.Token);
        if (api.IsFaulted) await api;
        using var http = new HttpClient { BaseAddress = new Uri(prefix), Timeout = TimeSpan.FromSeconds(5) };
        async Task<(int Status, string Text)> Post(string path, string ticket, int group = 1, string key = TestKey, bool nativeRequest = false)
        {
            using var request = new HttpRequestMessage(HttpMethod.Post, path);
            request.Headers.Add("X-Backend-Key", key);
            request.Content = new FormUrlEncodedContent(new Dictionary<string, string> {
                ["area"] = "1", ["group"] = group.ToString(), ["session"] = "http-gt", ["ticket"] = ticket,
                ["user"] = nativeRequest ? "alice" : "" });
            using var reply = await http.SendAsync(request, ct.Token);
            return ((int)reply.StatusCode, await reply.Content.ReadAsStringAsync(ct.Token));
        }
        try
        {
            token = store.Issue("alice", "realm0", "launcher-http");
            Check((await Post("ws/consume", token, key: "wrong-key")).Status == 403, "HTTP backend key required");
            Check((await Post("ws/consume", token, group: 2)).Status == 401, "HTTP wrong group rejected without burning ticket");
            var reply = await Post("ws/consume", token);
            Check(reply.Status == 200 && reply.Text == "OK\talice", "HTTP exact success response");
            Check((await Post("ws/consume", token)).Status == 401, "HTTP replay rejected");
            token = native.Issue("alice", "realm0", "http-gt");
            reply = await Post("consume", token, nativeRequest: true);
            Check(reply.Status == 200 && reply.Text == "OK", "native consume API retained");
        }
        finally { apiStop.Cancel(); await api; }
        await ClassAvailabilityTests.RunAsync(catalog);
        Console.WriteLine("All WS account tests passed; no real SQL account or production listener was used.");
    }
}

using System.Diagnostics;
using System.Net;
using System.Net.Sockets;
using Microsoft.Extensions.Configuration;
using Microsoft.Extensions.Logging.Abstractions;
namespace AccountServer;

internal static class ClassAvailabilityTests
{
    private static void Check(bool ok, string name)
    {
        if (!ok) throw new Exception("FAIL: class availability: " + name);
        Console.WriteLine("PASS: class availability: " + name);
    }
    private static async Task<TcpClient> ConnectAsync(IPEndPoint endpoint, CancellationToken ct)
    {
        var client = new TcpClient();
        try { await client.ConnectAsync(endpoint.Address, endpoint.Port, ct); return client; }
        catch { client.Dispose(); throw; }
    }
    private static async Task<bool> ClosedAsync(NetworkStream stream, CancellationToken ct)
    {
        try { return await stream.ReadAsync(new byte[1], ct) == 0; }
        catch (IOException) { return true; }
        catch (SocketException) { return true; }
    }
    private static async Task WaitActiveAsync(ClassAvailabilityServer server, int expected, CancellationToken ct)
    {
        var deadline = Stopwatch.StartNew();
        while (server.ActiveConnections != expected && deadline.Elapsed < TimeSpan.FromSeconds(1))
            await Task.Delay(5, ct);
        Check(server.ActiveConnections == expected, "active connection count " + expected);
    }
    internal static async Task RunAsync(ServerCatalog catalog)
    {
        var configured = ClassAvailabilityServer.ForCatalog(catalog);
        Check(configured.Length == 2 && configured[0].Port == 18702 && configured[1].Port == 18703,
            "each enabled realm uses WS port plus one");
        Check(configured.All(ep => IPAddress.IsLoopback(ep.Address)),
            "loopback WS endpoints keep loopback class-display binds");
        Check(!ClassAvailabilityServer.IsAssignableLocalAddress(IPAddress.Parse("8.8.8.8")),
            "non-local public IP is not assignable");
        var natCatalog = new ServerCatalog(new ConfigurationBuilder()
            .AddInMemoryCollection(new Dictionary<string, string?>
            {
                ["Servers:0:Id"] = "nat",
                ["Servers:0:Endpoint"] = "8.8.8.8:8701",
                ["Servers:0:WsEndpoint"] = "8.8.8.8:18701",
                ["Servers:0:ConnectionString"] = "unused-test-repository",
                ["Servers:0:BackendKey"] = "local-test-key-not-a-production-secret-123456",
                ["Servers:0:AreaId"] = "1",
                ["Servers:0:GroupId"] = "1",
            }).Build());
        var natBind = ClassAvailabilityServer.ForCatalog(natCatalog).Single();
        Check(IPAddress.Any.Equals(natBind.Address) && natBind.Port == 18702,
            "non-local WS endpoint falls back to 0.0.0.0 for class-display listen");
        using var stop = new CancellationTokenSource();
        using var deadline = new CancellationTokenSource(TimeSpan.FromSeconds(15));
        var ct = deadline.Token;
        await using var server = new ClassAvailabilityServer([new IPEndPoint(IPAddress.Loopback, 0)], NullLogger.Instance);
        var running = server.RunAsync(stop.Token);
        if (running.IsFaulted) await running;
        var endpoint = server.BoundEndpoints.Single();
        try
        {
            using (var client = await ConnectAsync(endpoint, ct))
            {
                var stream = client.GetStream();
                var wire = new byte[] { 6, 0, (byte)'C', (byte)'Q', (byte)'Y', (byte)'H', (byte)'R', (byte)'C' };
                await stream.WriteAsync(wire.AsMemory(0, 1), ct);
                await Task.Delay(10, ct);
                await stream.WriteAsync(wire.AsMemory(1, 3), ct);
                await Task.Delay(10, ct);
                await stream.WriteAsync(wire.AsMemory(4), ct);
                var reply = new byte[4]; await stream.ReadExactlyAsync(reply, ct);
                Check(reply.AsSpan().SequenceEqual(new byte[] { 2, 0, 1, 1 }), "fragmented exact CQYHRC request replies [1,1]");
                Check(await ClosedAsync(stream, ct), "one response then connection closes");
            }
            using (var client = await ConnectAsync(endpoint, ct))
            {
                var stream = client.GetStream();
                await stream.WriteAsync(new byte[] { 6, 0, (byte)'C', (byte)'Q', (byte)'Y', (byte)'H', (byte)'W', (byte)'2' }, ct);
                Check(await ClosedAsync(stream, ct), "gameplay RPC magic rejected with no reply");
            }
            using (var client = await ConnectAsync(endpoint, ct))
            {
                var stream = client.GetStream(); await stream.WriteAsync(new byte[] { 1, 2 }, ct);
                Check(await ClosedAsync(stream, ct), "513-byte frame rejected before allocating body");
            }
            using (var client = await ConnectAsync(endpoint, ct))
            {
                var stream = client.GetStream(); await stream.WriteAsync(new byte[] { 0, 0 }, ct);
                Check(await ClosedAsync(stream, ct), "zero length rejected");
            }
            using (var client = await ConnectAsync(endpoint, ct))
            {
                var stream = client.GetStream(); var elapsed = Stopwatch.StartNew();
                await stream.WriteAsync(new byte[] { 6 }, ct);
                Check(await ClosedAsync(stream, ct), "incomplete prefix times out and closes");
                Check(elapsed.Elapsed >= TimeSpan.FromSeconds(1.5) && elapsed.Elapsed < TimeSpan.FromSeconds(5),
                    "read deadline is two seconds");
            }
            await WaitActiveAsync(server, 0, ct);
            var held = new List<TcpClient>();
            try
            {
                for (var i = 0; i < ClassAvailabilityServer.ConnectionLimit; i++) held.Add(await ConnectAsync(endpoint, ct));
                await WaitActiveAsync(server, 32, ct);
                using var excess = await ConnectAsync(endpoint, ct);
                using var excessDeadline = CancellationTokenSource.CreateLinkedTokenSource(ct);
                excessDeadline.CancelAfter(TimeSpan.FromSeconds(1));
                Check(await ClosedAsync(excess.GetStream(), excessDeadline.Token), "33rd concurrent connection immediately rejected");
                Check(server.MaximumObservedConnections == 32, "global active limit never exceeds32");
            }
            finally { foreach (var client in held) client.Dispose(); }
            await WaitActiveAsync(server, 0, ct);
            using (var pending = await ConnectAsync(endpoint, ct))
            {
                await pending.GetStream().WriteAsync(new byte[] { 6 }, ct);
                await WaitActiveAsync(server, 1, ct);
                stop.Cancel();
                await running.WaitAsync(TimeSpan.FromSeconds(1), ct);
                Check(server.ActiveConnections == 0, "normal CTS shutdown drains incomplete sessions");
            }
        }
        finally { stop.Cancel(); await running; }
    }
}

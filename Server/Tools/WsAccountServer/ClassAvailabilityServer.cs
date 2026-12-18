using System.Buffers.Binary;
using System.Collections.Concurrent;
using System.Net;
using System.Net.Sockets;
using Microsoft.Extensions.Logging;
namespace AccountServer;

/// <summary>
/// Read-only class-display capability handshake. This is not a plugin gameplay RPC server.
/// Wire: ushort payloadLength=6, ASCII CQYHRC -> ushort payloadLength=2, bytes [1,1], then close.
/// </summary>
internal sealed class ClassAvailabilityServer : IAsyncDisposable
{
    internal const int ConnectionLimit = 32;
    internal const int MaximumFrameLength = 512;
    private static readonly TimeSpan SessionTimeout = TimeSpan.FromSeconds(2);
    private readonly IPEndPoint[] _endpoints;
    private readonly List<TcpListener> _listeners = [];
    private readonly object _listenerGate = new();
    private readonly ILogger _log;
    private readonly SemaphoreSlim _slots = new(ConnectionLimit, ConnectionLimit);
    private readonly ConcurrentDictionary<long, Task> _connections = new();
    private readonly CancellationTokenSource _stop = new();
    private Task? _run;
    private long _nextConnection;
    private int _started, _disposed, _active, _maximumObserved;
    internal int ActiveConnections => Volatile.Read(ref _active);
    internal int MaximumObservedConnections => Volatile.Read(ref _maximumObserved);
    internal IPEndPoint[] BoundEndpoints { get { lock (_listenerGate) return _listeners.Select(l => (IPEndPoint)l.LocalEndpoint).ToArray(); } }

    internal ClassAvailabilityServer(IEnumerable<IPEndPoint> endpoints, ILogger log)
    {
        _endpoints = endpoints.Distinct().ToArray();
        if (_endpoints.Length == 0) throw new ArgumentException("No class-availability endpoints");
        _log = log;
    }

    internal static IPEndPoint[] ForCatalog(ServerCatalog catalog)
    {
        return catalog.Realms.Where(r => r.Enabled).Select(realm =>
        {
            var endpoint = realm.WsEndpoint.Length == 0 ? realm.Endpoint : realm.WsEndpoint;
            if (!Uri.TryCreate("tcp://" + endpoint, UriKind.Absolute, out var uri)
                || uri.Port is < 1 or >= 65535)
                throw new InvalidOperationException("Class-availability requires a WS endpoint below port 65535");
            IPAddress address;
            if (uri.Host.Equals("localhost", StringComparison.OrdinalIgnoreCase)) address = IPAddress.Loopback;
            else if (!IPAddress.TryParse(uri.Host, out address!))
                throw new InvalidOperationException("Class-availability endpoint must use a local literal IP address");
            // Elastic/public NAT addresses are not assignable on the NIC. Keep advertising the
            // configured host via --ws-endpoint, but listen on all interfaces so TcpListener can start.
            else if (!IsAssignableLocalAddress(address))
                address = IPAddress.Any;
            return new IPEndPoint(address, uri.Port + 1);
        }).Distinct().ToArray();
    }

    internal static bool IsAssignableLocalAddress(IPAddress address)
    {
        if (IPAddress.Any.Equals(address) || IPAddress.IPv6Any.Equals(address) || IPAddress.IsLoopback(address))
            return true;
        try
        {
            foreach (var nic in System.Net.NetworkInformation.NetworkInterface.GetAllNetworkInterfaces())
            {
                if (nic.OperationalStatus != System.Net.NetworkInformation.OperationalStatus.Up) continue;
                foreach (var uni in nic.GetIPProperties().UnicastAddresses)
                {
                    if (uni.Address.Equals(address)) return true;
                }
            }
        }
        catch { }
        // Last resort: a probe bind catches stale APIPA / down-but-listed addresses.
        try
        {
            var listener = new TcpListener(new IPEndPoint(address, 0));
            listener.Start();
            listener.Stop();
            return true;
        }
        catch (SocketException) { return false; }
    }

    internal Task RunAsync(CancellationToken cancellationToken)
    {
        ObjectDisposedException.ThrowIf(Volatile.Read(ref _disposed) != 0, this);
        if (Interlocked.Exchange(ref _started, 1) != 0) throw new InvalidOperationException("Already started");
        return _run = RunCoreAsync(cancellationToken);
    }

    private async Task RunCoreAsync(CancellationToken cancellationToken)
    {
        using var linked = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken, _stop.Token);
        using var stopListeners = linked.Token.Register(StopListeners);
        try
        {
            foreach (var endpoint in _endpoints)
            {
                lock (_listenerGate)
                {
                    linked.Token.ThrowIfCancellationRequested();
                    var listener = new TcpListener(endpoint);
                    listener.Start(ConnectionLimit);
                    _listeners.Add(listener);
                    _log.LogInformation("Class-display CQYHRC only listening on {Endpoint}; gameplay RPC disabled", listener.LocalEndpoint);
                }
            }
            await Task.WhenAll(_listeners.Select(listener => AcceptLoopAsync(listener, linked.Token)));
        }
        catch (Exception ex) when (linked.IsCancellationRequested && ex is OperationCanceledException or SocketException or ObjectDisposedException) { }
        finally
        {
            linked.Cancel(); StopListeners();
            await Task.WhenAll(_connections.Values.ToArray());
        }
    }

    private void StopListeners()
    {
        lock (_listenerGate) foreach (var listener in _listeners) listener.Stop();
    }

    private async Task AcceptLoopAsync(TcpListener listener, CancellationToken ct)
    {
        while (!ct.IsCancellationRequested)
        {
            var client = await listener.AcceptTcpClientAsync(ct);
            client.NoDelay = true;
            if (!_slots.Wait(0)) { client.Dispose(); continue; }
            var id = Interlocked.Increment(ref _nextConnection);
            var task = HandleAsync(client, ct);
            _connections[id] = task;
            _ = task.ContinueWith(_ => { _connections.TryRemove(id, out var removed); },
                CancellationToken.None, TaskContinuationOptions.ExecuteSynchronously, TaskScheduler.Default);
        }
    }

    private async Task HandleAsync(TcpClient client, CancellationToken stop)
    {
        var active = Interlocked.Increment(ref _active);
        for (var maximum = Volatile.Read(ref _maximumObserved); active > maximum;
             maximum = Volatile.Read(ref _maximumObserved))
            if (Interlocked.CompareExchange(ref _maximumObserved, active, maximum) == maximum) break;
        using var deadline = CancellationTokenSource.CreateLinkedTokenSource(stop);
        deadline.CancelAfter(SessionTimeout);
        try
        {
            using (client)
            {
                var stream = client.GetStream();
                var header = new byte[2];
                await stream.ReadExactlyAsync(header, deadline.Token);
                var length = BinaryPrimitives.ReadUInt16LittleEndian(header);
                if (length > MaximumFrameLength || length != 6) return;
                var payload = new byte[length];
                await stream.ReadExactlyAsync(payload, deadline.Token);
                if (!payload.AsSpan().SequenceEqual("CQYHRC"u8)) return;
                await stream.WriteAsync(new byte[] { 2, 0, 1, 1 }, deadline.Token);
                // One read-only handshake per connection. Never dispatch or accept any plugin business message.
            }
        }
        catch (Exception ex) when (ex is OperationCanceledException or IOException or SocketException or ObjectDisposedException) { }
        finally { client.Dispose(); Interlocked.Decrement(ref _active); _slots.Release(); }
    }

    public async ValueTask DisposeAsync()
    {
        if (Interlocked.Exchange(ref _disposed, 1) != 0) return;
        _stop.Cancel(); StopListeners();
        try { if (_run is not null) await _run; }
        finally { _stop.Dispose(); _slots.Dispose(); }
    }
}

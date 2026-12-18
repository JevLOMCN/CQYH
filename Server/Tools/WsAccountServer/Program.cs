using System.Net;
using System.Net.Sockets;
using AccountServer;
using Microsoft.Extensions.Configuration;
using Microsoft.Extensions.Logging;

if (args.Contains("--self-test")) { await SelfTests.RunAsync(); return; }
string? Arg(string name) { var i = Array.IndexOf(args, name); return i >= 0 && i + 1 < args.Length ? args[i + 1] : null; }
var configPath = Path.GetFullPath(Arg("--config") ?? Path.Combine(AppContext.BaseDirectory, "appsettings.json"));
var config = new ConfigurationBuilder().SetBasePath(Path.GetDirectoryName(configPath)!)
    .AddJsonFile(Path.GetFileName(configPath), optional: false).AddEnvironmentVariables("ACCOUNT_SERVER_").Build();
var catalog = new ServerCatalog(config);
if (Arg("--ws-endpoint") is { } wsOverride)
{
    var parts = wsOverride.Split('=', 2);
    var realm = parts.Length == 2 ? catalog.Realms.SingleOrDefault(r => r.Id == parts[0]) : null;
    if (realm is null) throw new ArgumentException("--ws-endpoint requires realmId=host:port");
    realm.WsEndpoint = parts[1];
}
foreach (var r in catalog.Realms.Where(r => r.Enabled))
{
    var endpoint = r.WsEndpoint.Length == 0 ? r.Endpoint : r.WsEndpoint;
    if (!Uri.TryCreate("tcp://" + endpoint, UriKind.Absolute, out var uri) || uri.Port is < 1 or > 65535
        || endpoint.Any(c => char.IsWhiteSpace(c) || c is '/' or '\\' or '|' or '='))
        throw new InvalidOperationException("Invalid WS endpoint");
}
if (catalog.Realms.Where(r => r.Enabled).Select(r => r.WsEndpoint.Length == 0 ? r.Endpoint : r.WsEndpoint)
    .Distinct(StringComparer.OrdinalIgnoreCase).Count() != catalog.Realms.Count(r => r.Enabled))
    throw new InvalidOperationException("Duplicate WS endpoint");
var ttl = int.TryParse(config["TicketTtlSeconds"], out var t) ? t : 300;
if (ttl is < 1 or > 300) throw new InvalidOperationException("TicketTtlSeconds must be 1..300");
var wsTtl = int.TryParse(config["WsTicketTtlSeconds"], out var wt) ? wt : 300;
if (wsTtl is < 1 or > 300) throw new InvalidOperationException("WsTicketTtlSeconds must be 1..300");
var tickets = new TicketStore(TimeSpan.FromSeconds(ttl));
var wsTickets = new WsTicketStore(TimeSpan.FromSeconds(wsTtl));
using var factory = LoggerFactory.Create(b => b.AddSimpleConsole(o => { o.SingleLine = true; o.TimestampFormat = "HH:mm:ss "; }));
var log = factory.CreateLogger("WsAccountServer");
using var cts = new CancellationTokenSource();
Console.CancelKeyPress += (_, e) => { e.Cancel = true; cts.Cancel(); };
var backend = new BackendApi(catalog, tickets, wsTickets, log).RunAsync(config["BackendListen"] ?? "http://127.0.0.1:8012/", cts.Token);
if (backend.IsFaulted) await backend;
var addresses = new List<string> { config["Listen"] ?? "0.0.0.0:8011" };
if (Arg("--listen-alias") is { } alias) addresses.Add(alias);
var listeners = new List<TcpListener>();
ClassAvailabilityServer? classAvailability = null;
Task? classAvailabilityTask = null;
try
{
    foreach (var address in addresses)
    {
        var parts = address.Split(':');
        if (parts.Length != 2 || !IPAddress.TryParse(parts[0], out var ip) || !int.TryParse(parts[1], out var port) || port is < 1 or > 65535)
            throw new ArgumentException("Invalid account listen address");
        var listener = new TcpListener(ip, port); listener.Start(); listeners.Add(listener);
        log.LogInformation("WS account protocol listening on {Endpoint}", listener.LocalEndpoint);
    }
    if (args.Contains("--class-availability"))
    {
        classAvailability = new ClassAvailabilityServer(ClassAvailabilityServer.ForCatalog(catalog), log);
        classAvailabilityTask = classAvailability.RunAsync(cts.Token);
        if (classAvailabilityTask.IsFaulted) await classAvailabilityTask;
    }
    using var stop = cts.Token.Register(() => { foreach (var listener in listeners) listener.Stop(); });
    async Task AcceptLoop(TcpListener listener)
    {
        while (!cts.IsCancellationRequested)
        {
            var client = await listener.AcceptTcpClientAsync(cts.Token); client.NoDelay = true;
            _ = new AccountSessionHandler(client, catalog, wsTickets, log).RunAsync(cts.Token);
        }
    }
    var accepts = Task.WhenAll(listeners.Select(AcceptLoop));
    await await Task.WhenAny(classAvailabilityTask is null
        ? new[] { accepts, backend } : new[] { accepts, backend, classAvailabilityTask });
}
catch (Exception) when (cts.IsCancellationRequested) { }
finally
{
    cts.Cancel(); foreach (var listener in listeners) listener.Stop();
    if (classAvailability is not null) await classAvailability.DisposeAsync();
    try { await backend; } catch (OperationCanceledException) { }
}

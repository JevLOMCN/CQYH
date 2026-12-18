using System.Buffers.Binary;
using System.Net;
using System.Net.Sockets;
using System.Security.Cryptography;
using System.Text.Json;
using Wushuang.Launcher.Core;

static void Check(bool ok, string name) { if (!ok) throw new Exception("FAIL: " + name); Console.WriteLine("PASS: " + name); }
if (args.Contains("--probe-cleanup")) { await ProbeLauncher.CleanupAsync(args); return; }
if (args.Contains("--probe-launch")) { await ProbeLauncher.RunAsync(args); return; }
using var lifetime = new CancellationTokenSource(TimeSpan.FromSeconds(30));
var ct = lifetime.Token;
if (args.Contains("--repair-profile"))
{
    var index = Array.IndexOf(args, "--repair-profile");
    if (index + 1 >= args.Length) throw new ArgumentException("Client root is required");
    var repaired = GameProfileInitializer.EnsureForClient(args[index + 1], LauncherSettings.DefaultDocumentsGameFolder, gameRunning: false, Console.WriteLine);
    var folder = LauncherSettings.DefaultDocumentsGameFolder;
    var directory = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Personal), "My Games", folder, "MMOGame", "Config");
    var names = typeof(GameProfileInitializer).Assembly.GetManifestResourceNames().Where(n => n.StartsWith("Wushuang.Launcher.ClientProfile.", StringComparison.Ordinal) && (n.EndsWith(".ini") || n.EndsWith(".enc"))).Select(n => n["Wushuang.Launcher.ClientProfile.".Length..]).ToArray();
    Check(names.Length == 20 && names.All(n => File.Exists(Path.Combine(directory, n)) && GameProfileInitializer.IsValid(n, File.ReadAllBytes(Path.Combine(directory, n)), folder)), "all 20 configured user-profile files validated");
    Console.WriteLine("Profile repair completed; configured " + folder + " directory synchronized; files written=" + repaired);
    return;
}
if (args.Contains("--live-status"))
{
    using var http = new HttpClient();
    var list = await new ServerListService(http).LoadAsync("http://127.0.0.1:8080/http/list.txt", ct);
    var settings = new LauncherSettings(); settings.ApplyServerList(list);
    Check(ServerEndpoint.Parse(settings.AccountServer).Port == 8011, "live list supplies account endpoint 8011");
    foreach (var server in list.Servers)
    {
        var result = await ServerStatusProbe.ProbeAsync(server.Endpoint, TimeSpan.FromSeconds(3), ct);
        Check(result.Availability is ServerAvailability.Initializing or ServerAvailability.Ready or ServerAvailability.Maintenance,
            "live game gate returned valid versioned status");
        Console.WriteLine("LIVE STATUS: " + result.Availability + "; ActiveSessions=" + result.ActiveSessions);
    }
    return;
}
if (args.Contains("--live-register"))
{
    var account = "wsd" + Convert.ToHexString(RandomNumberGenerator.GetBytes(4)).ToLowerInvariant();
    var password = Convert.ToHexString(RandomNumberGenerator.GetBytes(8));
    var game = new ServerEndpoint("10.0.144.46", 18701);
    var request = new RegistrationRequest(account, password, password, "测试问题", "测试答案", "", "", "", game);
    await new AccountRegistrationService().RegisterAsync(new ServerEndpoint("127.0.0.1", 8011), request, TimeSpan.FromSeconds(10), ct);
    var credentialPath = @"D:\1.05\server-runtime\ws-launcher-test-account.private.json";
    File.WriteAllText(credentialPath, JsonSerializer.Serialize(new { account, password, createdBy = "WsLauncher.Tests --live-register", gameEndpoint = game.ToString() }));
    Console.WriteLine("PASS: real TCP registration succeeded; only the newly created test account retained; credentials saved privately outside repository.");
    return;
}

async Task<ServerStatusResult> FakeStatus(byte state, bool invalid = false, bool stall = false)
{
    using var listener = new TcpListener(IPAddress.Loopback, 0); listener.Start();
    var port = ((IPEndPoint)listener.LocalEndpoint).Port;
    var server = Task.Run(async () =>
    {
        using var accepted = await listener.AcceptTcpClientAsync(ct); var stream = accepted.GetStream();
        var request = new byte[2]; await stream.ReadExactlyAsync(request, ct);
        Check(BinaryPrimitives.ReadUInt16LittleEndian(request) == 1013, "status uses game endpoint protocol 1013");
        if (stall) { await Task.Delay(250, ct); return; }
        var reply = new byte[8]; BinaryPrimitives.WriteUInt16LittleEndian(reply, invalid ? (ushort)999 : (ushort)1014);
        reply[2] = 1; reply[3] = state; BinaryPrimitives.WriteUInt32LittleEndian(reply.AsSpan(4), 7);
        await stream.WriteAsync(reply.AsMemory(0, 1), ct); await Task.Delay(10, ct); await stream.WriteAsync(reply.AsMemory(1), ct);
    }, ct);
    var result = await ServerStatusProbe.ProbeAsync(new("127.0.0.1", port), TimeSpan.FromMilliseconds(stall ? 100 : 1500), ct);
    await server; return result;
}
var ready = await FakeStatus(1);
Check(ready.CanLogin && ready.ActiveSessions == 7, "fragmented ready reply decoded with active sessions");
Check((await FakeStatus(0)).Availability == ServerAvailability.Initializing, "initializing cannot log in");
Check((await FakeStatus(2)).Availability == ServerAvailability.Maintenance, "maintenance cannot log in");
Check((await FakeStatus(1, invalid: true)).Availability == ServerAvailability.Reachable, "unexpected packet never shown ready");
Check((await FakeStatus(1, stall: true)).Availability == ServerAvailability.Reachable, "connected timeout is status unknown");
using (var closed = new TcpListener(IPAddress.Loopback, 0))
{
    closed.Start(); var port = ((IPEndPoint)closed.LocalEndpoint).Port; closed.Stop();
    Check((await ServerStatusProbe.ProbeAsync(new("127.0.0.1", port), TimeSpan.FromSeconds(1), ct)).Availability == ServerAvailability.Offline, "connection refused is offline");
}
Check(!ServerStatusProbe.ParseReply(new byte[7]).CanLogin, "short status reply rejected");
using (var cancel = new CancellationTokenSource())
{
    cancel.Cancel(); var cancelled = false;
    try { await ServerStatusProbe.ProbeAsync(new("127.0.0.1", 1), TimeSpan.FromSeconds(1), cancel.Token); }
    catch (OperationCanceledException) { cancelled = true; }
    Check(cancelled, "caller cancellation preserved");
}
var parsed = ServerListService.Parse("[登录设置]\nAccountSrvHost=127.0.0.1:8011\n[服务器列表]\n本地|local1|本机一区|10.0.144.46:18701|0|0||1|1|true");
var settings2 = new LauncherSettings { AccountServer = "127.0.0.1:8001" }; settings2.ApplyServerList(parsed);
Check(settings2.AccountServer == "127.0.0.1:8011", "list account endpoint overrides embedded fallback");
var temp = Path.Combine(Path.GetTempPath(), "WsLauncherTests-" + Guid.NewGuid().ToString("N"));
try
{
    Directory.CreateDirectory(Path.Combine(temp, "Binaries", "Win64"));
    File.WriteAllBytes(Path.Combine(temp, LauncherSettings.GameRelativePath), [0]);
    Check(LauncherSettings.ResolveInstalledClientRoot(@"C:\nonexistent-old-client", temp) == temp, "adjacent client overrides stale C-drive setting");
}
finally { Directory.Delete(temp, true); }
var request2 = new RegistrationRequest("Testabc", "abc12345", "abc12345", "测试问题", "测试答案", "", "", "", new("127.0.0.1", 18701));
Check(request2.ToPayload().Split('/').Length == 8 && request2.ToPayload().EndsWith("/127.0.0.1:18701"), "registration preserves eight-field realm protocol");
var badPassword = false;
try { new RegistrationRequest("Testabc", "bad pass", "bad pass", "测试问题", "测试答案", "", "", "", new("127.0.0.1", 18701)).ToPayload(); }
catch (ArgumentException) { badPassword = true; }
Check(badPassword, "registration rejects unsupported whitespace password locally");
async Task RegistrationReply(bool success)
{
    using var listener = new TcpListener(IPAddress.Loopback, 0); listener.Start(); var port = ((IPEndPoint)listener.LocalEndpoint).Port;
    var server = Task.Run(async () =>
    {
        using var tcp = await listener.AcceptTcpClientAsync(ct); var stream = tcp.GetStream();
        var header = new byte[4]; await stream.ReadExactlyAsync(header, ct);
        Check(BinaryPrimitives.ReadUInt16LittleEndian(header) == 1282, "registration request ID is 1282");
        var payload = new byte[BinaryPrimitives.ReadUInt16LittleEndian(header.AsSpan(2)) - 4]; await stream.ReadExactlyAsync(payload, ct);
        if (success) await stream.WriteAsync(new byte[] { 2, 5 }, ct);
        else await stream.WriteAsync(AccountProtocol.Encode(1283, "注册被拒绝"), ct);
    }, ct);
    var denied = false;
    try { await new AccountRegistrationService().RegisterAsync(new("127.0.0.1", port), request2, TimeSpan.FromSeconds(2), ct); }
    catch (InvalidOperationException) { denied = true; }
    await server; Check(denied != success, success ? "fixed two-byte registration success handled" : "registration rejection surfaced");
}
await RegistrationReply(true); await RegistrationReply(false);
var defaultText = "[Windows.StandardUser]\r\nMyDocumentsSubDirName=SS_CQYH3D\r\n";
foreach (var encoding in new System.Text.Encoding[] { new System.Text.UTF8Encoding(false), new System.Text.UTF8Encoding(true), System.Text.Encoding.Unicode, System.Text.Encoding.BigEndianUnicode })
{
    var plain = encoding.GetPreamble().Concat(encoding.GetBytes(defaultText)).ToArray();
    Check(GameProfileInitializer.ResolveDocumentsGameFolderFromPlaintext(plain, "BY_CQYH3D") == "SS_CQYH3D", "installed DefaultEngine folder overrides props for " + encoding.WebName);
}
var invalidFolder = false;
try { GameProfileInitializer.ResolveDocumentsGameFolderFromPlaintext(System.Text.Encoding.UTF8.GetBytes("[Windows.StandardUser]\nMyDocumentsSubDirName=../escape"), "BY_CQYH3D"); }
catch (InvalidDataException) { invalidFolder = true; }
Check(invalidFolder, "DefaultEngine path traversal rejected");
using (var decoderStream = typeof(GameProfileInitializer).Assembly.GetManifestResourceStream("Wushuang.Launcher.ClientProfile.decoder.bin")!)
{
    using var memory = new MemoryStream(); decoderStream.CopyTo(memory); var decoder = memory.ToArray();
    var plain = System.Text.Encoding.UTF8.GetBytes(defaultText); var encrypted = new byte[plain.Length];
    for (var i = 0; i < plain.Length; i++)
    {
        var cipherByte = Enumerable.Range(0, 256).Single(value => decoder[value * 256 + (i & 255)] == plain[i]);
        encrypted[i] = (byte)cipherByte;
    }
    Check(GameProfileInitializer.ResolveDocumentsGameFolderFromDefaultEngine(encrypted, "BY_CQYH3D") == "SS_CQYH3D", "encrypted native DefaultEngine uses matching position decoder");
}
var profileTemp = Path.Combine(Path.GetTempPath(), "WsLauncherProfileTests-" + Guid.NewGuid().ToString("N"));
try
{
    var blocked = false;
    try { GameProfileInitializer.EnsureDirectory(profileTemp, "SS_CQYH3D", gameRunning: true); }
    catch (IOException) { blocked = true; }
    Check(blocked && !Directory.Exists(profileTemp), "running game prevents profile creation or overwrite");
    Check(GameProfileInitializer.EnsureDirectory(profileTemp, "SS_CQYH3D") == 20, "complete profile created in selected directory");
    var enginePath = Path.Combine(profileTemp, "MMOEngine.ini"); var before = File.ReadAllBytes(enginePath);
    Check(GameProfileInitializer.IsValid("MMOEngine.ini", before, "SS_CQYH3D"), "generated engine profile has matching document folder and cooked paths");
    Check(GameProfileInitializer.EnsureDirectory(profileTemp, "SS_CQYH3D", gameRunning: true) == 0 && before.SequenceEqual(File.ReadAllBytes(enginePath)), "valid running profile is unchanged");
}
finally { if (Directory.Exists(profileTemp)) Directory.Delete(profileTemp, true); }
using (var decoderStream = typeof(GameProfileInitializer).Assembly.GetManifestResourceStream("Wushuang.Launcher.ClientProfile.decoder.bin")!)
{
    using var memory = new MemoryStream(); decoderStream.CopyTo(memory); var decoder = memory.ToArray();
    byte[] Encrypt(byte[] plain)
    {
        var encrypted = new byte[plain.Length];
        for (var i = 0; i < plain.Length; i++) encrypted[i] = (byte)Enumerable.Range(0, 256).Single(v => decoder[v * 256 + (i & 255)] == plain[i]);
        return encrypted;
    }
    byte[] Decrypt(byte[] cipher) => cipher.Select((b, i) => decoder[b * 256 + (i & 255)]).ToArray();
    var source = "[Other]\r\nMyDocumentsSubDirName=LEAVE_THIS\r\n[Windows.StandardUser]\r\nMyDocumentsSubDirName=SS_CQYH3D\r\n[Other2]\r\nKeep=123\r\n";
    foreach (var encoding in new System.Text.Encoding[] { new System.Text.UTF8Encoding(false), new System.Text.UTF8Encoding(true), System.Text.Encoding.Unicode, System.Text.Encoding.BigEndianUnicode })
    {
        var plain = encoding.GetPreamble().Concat(encoding.GetBytes(source)).ToArray();
        var patched = GameProfileInitializer.PatchDefaultEngineDocumentsDirectory(Encrypt(plain), "JJMIR");
        var expected = encoding.GetPreamble().Concat(encoding.GetBytes(source.Replace("SS_CQYH3D", "JJMIR"))).ToArray();
        Check(Decrypt(patched).SequenceEqual(expected), "only selected document field changes with BOM preserved: " + encoding.WebName);
        Check(GameProfileInitializer.ResolveDocumentsGameFolderFromDefaultEngine(patched, "BY_CQYH3D") == "JJMIR", "patched installed client reads JJMIR");
    }
    var directory = Path.Combine(Path.GetTempPath(), "WsLauncherReadonlyTests-" + Guid.NewGuid().ToString("N"));
    Directory.CreateDirectory(directory); var path = Path.Combine(directory, "DefaultEngine.ini");
    try
    {
        var original = Encrypt(System.Text.Encoding.UTF8.GetBytes(source)); File.WriteAllBytes(path, original); File.SetAttributes(path, FileAttributes.ReadOnly);
        var refused = false;
        try { GameProfileInitializer.SynchronizeClientDocumentsDirectory(path, "JJMIR", gameRunning: true); }
        catch (IOException) { refused = true; }
        Check(refused && original.SequenceEqual(File.ReadAllBytes(path)), "running game blocks DefaultEngine rewrite");
        Check(GameProfileInitializer.SynchronizeClientDocumentsDirectory(path, "JJMIR", gameRunning: false), "readonly DefaultEngine safely replaced when game stopped");
        Check((File.GetAttributes(path) & FileAttributes.ReadOnly) != 0, "readonly attribute preserved after atomic replacement");
        Check(!GameProfileInitializer.SynchronizeClientDocumentsDirectory(path, "JJMIR", gameRunning: true), "already synchronized client remains untouched while running");
        var profiles = Path.Combine(directory, "profiles"); GameProfileInitializer.EnsureDirectory(profiles, "JJMIR");
        var engine = Path.Combine(profiles, "MMOEngine.ini");
        var enginePlain = Decrypt(File.ReadAllBytes(engine));
        var engineText = System.Text.Encoding.Unicode.GetString(enginePlain, 2, enginePlain.Length - 2);
        Check(engineText.Contains("MyDocumentsSubDirName=JJMIR\r\n"), "generated MMOEngine preserves native-required CRLF after document name");
        File.WriteAllBytes(engine, [1, 2, 3]); File.SetAttributes(engine, FileAttributes.ReadOnly);
        Check(GameProfileInitializer.EnsureDirectory(profiles, "JJMIR") == 1 && GameProfileInitializer.IsValid("MMOEngine.ini", File.ReadAllBytes(engine), "JJMIR"), "invalid readonly user profile is repaired without changing other files");
    }
    finally
    {
        foreach (var file in Directory.EnumerateFiles(directory, "*", SearchOption.AllDirectories)) File.SetAttributes(file, FileAttributes.Normal);
        Directory.Delete(directory, true);
    }
}
using (var stream = typeof(SevenProfessionProfile).Assembly.GetManifestResourceStream("Wushuang.Launcher.ClientProfile.ProfessionalConfig7.json")!)
{
    var arrays = JsonSerializer.Deserialize<Dictionary<string, string[]>>(stream)!;
    string MakeText(int professions) => "[UserPreferences]\r\nKeep=custom-choice\r\n[ProfessionalConfig]\r\n" +
        string.Concat(arrays.Select(pair => "; keep comment " + pair.Key + "\r\n" + string.Concat(pair.Value.Take(professions).Select(v => "+" + pair.Key + "=" + v + "\r\n")))) + "OtherSetting=unchanged\r\n[Other]\r\nProfessionalName=unrelated\r\n";
    var six = MakeText(6); var seven = MakeText(7); var repaired = SevenProfessionProfile.RepairText(six);
    Check(repaired == seven, "six-to-seven repair only inserts fourteen exact reference rows and preserves all other bytes");
    Check(SevenProfessionProfile.RepairText(seven) == seven, "complete seven-profession config is idempotent");
    var oldScale = seven.Replace("SelectDrawScale=6:125,100", "SelectDrawScale=6:100,100");
    Check(SevenProfessionProfile.RepairText(oldScale) == seven, "only seventh draw-scale value changes from 100 to reference 125");
    var rejected = false;
    try { SevenProfessionProfile.RepairText(six.Replace("ProfessionalTotem=warrior", "ProfessionalTotem=custom-first-class")); }
    catch (InvalidDataException) { rejected = true; }
    Check(rejected, "incompatible first-six profession rows rejected without replacing section");
    using var decoderStream = typeof(GameProfileInitializer).Assembly.GetManifestResourceStream("Wushuang.Launcher.ClientProfile.decoder.bin")!;
    using var memory = new MemoryStream(); decoderStream.CopyTo(memory); var decoder = memory.ToArray();
    byte[] Encrypt(byte[] plain)
    {
        var encrypted = new byte[plain.Length];
        for (var i = 0; i < plain.Length; i++) encrypted[i] = (byte)Enumerable.Range(0, 256).Single(v => decoder[v * 256 + (i & 255)] == plain[i]);
        return encrypted;
    }
    byte[] Decrypt(byte[] cipher) => cipher.Select((b, i) => decoder[b * 256 + (i & 255)]).ToArray();
    foreach (var encoding in new System.Text.Encoding[] { new System.Text.UTF8Encoding(false), new System.Text.UTF8Encoding(true), System.Text.Encoding.Unicode, System.Text.Encoding.BigEndianUnicode })
    {
        var plain = encoding.GetPreamble().Concat(encoding.GetBytes(six)).ToArray(); var expected = encoding.GetPreamble().Concat(encoding.GetBytes(seven)).ToArray();
        Check(Decrypt(GameProfileInitializer.RepairSevenProfessionGameProfile(Encrypt(plain))).SequenceEqual(expected), "encrypted seven-profession patch preserves encoding/BOM/CRLF: " + encoding.WebName);
    }
    var directory = Path.Combine(Path.GetTempPath(), "WsLauncherSevenTests-" + Guid.NewGuid().ToString("N"));
    try
    {
        GameProfileInitializer.EnsureDirectory(directory, "JJMIR");
        var path = Path.Combine(directory, "MMOGame.ini"); var sixBytes = Encrypt(System.Text.Encoding.Unicode.GetPreamble().Concat(System.Text.Encoding.Unicode.GetBytes(six)).ToArray());
        File.WriteAllBytes(path, sixBytes); var blocked = false;
        try { GameProfileInitializer.EnsureDirectory(directory, "JJMIR", gameRunning: true); }
        catch (IOException) { blocked = true; }
        Check(blocked && sixBytes.SequenceEqual(File.ReadAllBytes(path)), "running game blocks profession profile overwrite");
        Check(GameProfileInitializer.EnsureDirectory(directory, "JJMIR") == 1, "existing six-profession user profile patched instead of wholesale template reset");
        var patched = Decrypt(File.ReadAllBytes(path));
        Check(System.Text.Encoding.Unicode.GetString(patched, 2, patched.Length - 2) == seven, "user preferences and unrelated sections survive runtime repair");
        Check(GameProfileInitializer.EnsureDirectory(directory, "JJMIR") == 0, "next startup keeps valid profession repair without rewriting files");
        var defaults = Path.Combine(directory, "DefaultGame.ini"); File.WriteAllBytes(defaults, sixBytes);
        blocked = false;
        try { GameProfileInitializer.SynchronizeSevenProfessionConfig(defaults, gameRunning: true); } catch (IOException) { blocked = true; }
        Check(blocked && sixBytes.SequenceEqual(File.ReadAllBytes(defaults)), "running game blocks installed DefaultGame profession rewrite");
        Check(GameProfileInitializer.SynchronizeSevenProfessionConfig(defaults, gameRunning: false), "installed DefaultGame can receive the same scoped overlay");
    }
    finally
    {
        foreach (var file in Directory.EnumerateFiles(directory, "*", SearchOption.AllDirectories)) File.SetAttributes(file, FileAttributes.Normal);
        Directory.Delete(directory, true);
    }
}
Console.WriteLine("All launcher protocol and configuration tests passed.");

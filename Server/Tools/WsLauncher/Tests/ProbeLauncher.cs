using System.Diagnostics;
using System.Security.Cryptography;
using System.Text.Json;
using System.Xml.Linq;
using MySqlConnector;
using Wushuang.Launcher.Core;

internal static class ProbeLauncher
{
    public static async Task RunAsync(string[] args)
    {
        string? Option(string name) { var i = Array.IndexOf(args, name); return i >= 0 && i + 1 < args.Length ? args[i + 1] : null; }
        var clientRoot = Option("--client-root") ?? @"D:\WSCY\CQYH_无双\CQYH_无双";
        var propsPath = Option("--private-props") ?? @"D:\WSCY\CQYH_无双\login-dotnet8\LauncherBuild.props";
        var accountConfig = Option("--account-config") ?? @"D:\AccountServer\appsettings.json";
        if (Process.GetProcessesByName("MMOGame-Win64-Shipping").Length != 0)
            throw new InvalidOperationException("A Shipping client is already running; the probe will not interfere with it.");
        var props = XDocument.Load(propsPath);
        string Property(string name) => props.Descendants(name).FirstOrDefault()?.Value ?? "";
        var settings = new LauncherSettings {
            ClientRoot = clientRoot,
            ListUrl = Option("--list-url") ?? "http://127.0.0.1:8080/http/list.txt",
            AccountServer = "127.0.0.1:8011",
            DocumentsGameFolder = Property("DocumentsGameFolder") is { Length: > 0 } folder ? folder : LauncherSettings.DefaultDocumentsGameFolder,
            LaunchMode = "Auto", NetworkTimeoutSeconds = 15, ListKey = Property("ListKey")
        };
        using var http = new HttpClient { Timeout = TimeSpan.FromSeconds(15) };
        var list = await new ServerListService(http).LoadAsync(settings.ListUrl, CancellationToken.None, settings.ListKey);
        settings.ApplyServerList(list);
        var server = list.Servers.FirstOrDefault() ?? throw new InvalidDataException("No realm is available");
        var state = await ServerStatusProbe.ProbeAsync(server.Endpoint, TimeSpan.FromSeconds(3), CancellationToken.None);
        if (!state.CanLogin) throw new InvalidOperationException(state.Description);
        GameLauncher.ValidateClient(clientRoot);
        var config = JsonDocument.Parse(File.ReadAllText(accountConfig));
        var realm = config.RootElement.GetProperty("Servers").EnumerateArray().Single(r => r.GetProperty("Id").GetString() == server.Name);
        var connectionString = realm.GetProperty("ConnectionString").GetString()!;
        var user = "wsp" + Convert.ToHexString(RandomNumberGenerator.GetBytes(4)).ToLowerInvariant();
        var password = Convert.ToHexString(RandomNumberGenerator.GetBytes(8));
        var journal = Option("--journal") ?? @"D:\1.05\server-runtime\ws-probe-launch." + Environment.ProcessId + ".private.json";
        var record = new Dictionary<string, object?> { ["account"] = user, ["password"] = password, ["ownedBy"] = "WsLauncher.Tests --probe-launch", ["realmId"] = server.Name, ["launcherPid"] = Environment.ProcessId, ["startedAt"] = DateTimeOffset.Now, ["status"] = "registering" };
        void Save() => File.WriteAllText(journal, JsonSerializer.Serialize(record, new JsonSerializerOptions { WriteIndented = true }));
        void Log(string message) => Console.WriteLine("[probe] " + LogRedactor.HideServerAddresses(message, new[] { server.Endpoint, ServerEndpoint.Parse(settings.AccountServer) }));
        bool created = false;
        try
        {
            await new AccountRegistrationService().RegisterAsync(ServerEndpoint.Parse(settings.AccountServer),
                new(user, password, password, "测试问题", "测试答案", "", "", "", server.Endpoint), TimeSpan.FromSeconds(15), CancellationToken.None);
            created = true; record["status"] = "registered"; Save();
            await using var accountSession = new AccountSession(Log);
            var ticket = await accountSession.LoginAndGetTicketAsync(ServerEndpoint.Parse(settings.AccountServer), server, user, password,
                "", TimeSpan.FromSeconds(15), CancellationToken.None);
            using var process = await new GameLauncher(Log).StartAsync(settings, server, user, ticket, CancellationToken.None,
                accountSession.InvitationCode, Property("ClientKey"));
            record["gamePid"] = process.Id; record["status"] = "game-running"; Save();
            Console.WriteLine("PROBE_GAME_PID=" + process.Id);
            Console.WriteLine("PROBE_JOURNAL=" + journal);
            // Keep the legitimate account-session heartbeat alive while the owner inspects the client.
            await process.WaitForExitAsync();
            record["gameExitCode"] = process.ExitCode; record["status"] = "game-exited"; Save();
        }
        finally
        {
            if (created)
            {
                try
                {
                    await using var db = new MySqlConnection(connectionString); await db.OpenAsync();
                    await using var command = new MySqlCommand("DELETE FROM `user` WHERE UserName=@u AND BINARY Password=@p AND NOT EXISTS (SELECT 1 FROM role WHERE UserName=@u)", db);
                    command.Parameters.AddWithValue("@u", user); command.Parameters.AddWithValue("@p", password);
                    var count = await command.ExecuteNonQueryAsync();
                    record["accountRemoved"] = count == 1;
                    if (count == 1) { record["password"] = ""; record["status"] = "cleaned-up"; }
                    else record["status"] = "retained-character-or-account-changed";
                    Save(); Console.WriteLine("PROBE_CLEANUP=" + (count == 1 ? "removed-own-empty-account" : "retained-account-with-character-or-changed-state"));
                }
                catch (Exception ex) { record["cleanupErrorType"] = ex.GetType().Name; if (ex is MySqlException sqlError) record["cleanupMySqlNumber"] = sqlError.Number; Save(); Console.WriteLine("PROBE_CLEANUP=retained-for-owner-review"); }
            }
        }
    }
    public static async Task CleanupAsync(string[] args)
    {
        string? Option(string name) { var i = Array.IndexOf(args, name); return i >= 0 && i + 1 < args.Length ? args[i + 1] : null; }
        var journalPath = Option("--probe-cleanup") ?? throw new ArgumentException("Private journal path required");
        var node = System.Text.Json.Nodes.JsonNode.Parse(File.ReadAllText(journalPath))!.AsObject();
        if (node["accountRemoved"]?.GetValue<bool>() == true) { Console.WriteLine("PROBE_CLEANUP=already-cleaned"); return; }
        var user = node["account"]?.GetValue<string>() ?? ""; var password = node["password"]?.GetValue<string>() ?? "";
        if (node["ownedBy"]?.GetValue<string>() != "WsLauncher.Tests --probe-launch"
            || !System.Text.RegularExpressions.Regex.IsMatch(user, "^wsp[0-9a-f]{8}$")
            || !System.Text.RegularExpressions.Regex.IsMatch(password, "^[0-9A-F]{16}$"))
            throw new InvalidDataException("Journal is not an owned probe account; refusing cleanup");
        if (node["gamePid"] is { } pidValue)
        {
            try { using var process = Process.GetProcessById(pidValue.GetValue<int>()); if (!process.HasExited) throw new IOException("Probe game is still running; refusing cleanup"); }
            catch (ArgumentException) { }
        }
        var config = JsonDocument.Parse(File.ReadAllText(Option("--account-config") ?? @"D:\AccountServer\appsettings.json"));
        var realms = config.RootElement.GetProperty("Servers").EnumerateArray().ToArray();
        var realmId = node["realmId"]?.GetValue<string>();
        var realm = realmId is null ? realms.Single() : realms.Single(r => r.GetProperty("Id").GetString() == realmId);
        var connectionString = realm.GetProperty("ConnectionString").GetString()!;
        var database = new MySqlConnectionStringBuilder(connectionString).Database;
        if (!System.Text.RegularExpressions.Regex.IsMatch(database, "^[A-Za-z0-9_]+$")) throw new InvalidDataException("Unsupported database identifier");
        var count = 0;
        try
        {
            if (Option("--cleanup-admin-config") is { } adminConfig)
            {
                // Explicit operator-selected administrative client config; no grant changes or launcher elevation workaround.
                var sql = $"DELETE FROM `{database}`.`user` WHERE UserName='{user}' AND BINARY Password='{password}' AND NOT EXISTS (SELECT 1 FROM `{database}`.role WHERE UserName='{user}'); SELECT ROW_COUNT();";
                var psi = new ProcessStartInfo(@"D:\1.05\server-runtime\vendor\mysql-26.10.0-winx64\bin\mysql.exe") { UseShellExecute = false, CreateNoWindow = true, RedirectStandardInput = true, RedirectStandardOutput = true, RedirectStandardError = true };
                foreach (var arg in new[] { "--defaults-file=" + Path.GetFullPath(adminConfig), "--host=127.0.0.1", "--port=33360", "--user=root", "--batch", "--skip-column-names", "--connect-timeout=5" }) psi.ArgumentList.Add(arg);
                using var mysql = Process.Start(psi) ?? throw new IOException("Administrative SQL client did not start");
                await mysql.StandardInput.WriteAsync(sql); mysql.StandardInput.Close();
                var outputTask = mysql.StandardOutput.ReadToEndAsync(); var errorTask = mysql.StandardError.ReadToEndAsync(); await mysql.WaitForExitAsync();
                var output = await outputTask; await errorTask;
                if (mysql.ExitCode != 0 || !int.TryParse(output.Trim(), out count) || count is < 0 or > 1) throw new IOException("Administrative cleanup failed; credentials and SQL were not logged");
            }
            else
            {
                await using var db = new MySqlConnection(connectionString); await db.OpenAsync();
                await using var command = new MySqlCommand("DELETE FROM `user` WHERE UserName=@u AND BINARY Password=@p AND NOT EXISTS (SELECT 1 FROM role WHERE UserName=@u)", db);
                command.Parameters.AddWithValue("@u", user); command.Parameters.AddWithValue("@p", password); count = await command.ExecuteNonQueryAsync();
            }
            node["accountRemoved"] = count == 1;
            node["status"] = count == 1 ? "cleaned-up" : "retained-character-or-account-changed";
            if (count == 1) node["password"] = "";
            File.WriteAllText(journalPath, node.ToJsonString(new JsonSerializerOptions { WriteIndented = true }));
            Console.WriteLine("PROBE_CLEANUP=" + (count == 1 ? "removed-own-empty-account" : "retained-account-with-character-or-changed-state"));
        }
        catch (MySqlException ex)
        {
            node["cleanupMySqlNumber"] = ex.Number;
            File.WriteAllText(journalPath, node.ToJsonString(new JsonSerializerOptions { WriteIndented = true }));
            Console.WriteLine("PROBE_CLEANUP=retained-mysql-error-" + ex.Number);
            throw new IOException("Probe cleanup SQL permission or availability failed; no account was removed");
        }
    }

}

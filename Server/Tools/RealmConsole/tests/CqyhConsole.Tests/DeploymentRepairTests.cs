using System.Net;
using System.Net.Sockets;
using System.Text.Json;
using CqyhConsole.Core;

namespace CqyhConsole.Tests;

public sealed class DeploymentRepairTests
{
    [Theory]
    [InlineData("8.155.140.129", "0.0.0.0")]
    [InlineData("203.0.113.9", "0.0.0.0")]
    [InlineData("127.0.0.1", "127.0.0.1")]
    public void Gate_binding_is_separate_from_advertised_endpoint(string advertised, string listen) =>
        Assert.Equal(listen, EndpointConfig.GateListenAddress(advertised));

    [Fact]
    public void Account_image_ownership_requires_exact_image_not_port_or_path_prefix()
    {
        var root = Path.Combine(Path.GetTempPath(), "cqyh-owner-" + Guid.NewGuid().ToString("N"));
        Assert.True(AccountServerProcessManager.IsOwnedAccountImage(root, Path.Combine(root, "account", "WsAccountServer.exe")));
        Assert.False(AccountServerProcessManager.IsOwnedAccountImage(root, Path.Combine(root, "account-other", "WsAccountServer.exe")));
        Assert.False(AccountServerProcessManager.IsOwnedAccountImage(root, Path.Combine(root, "account", "python.exe")));
    }

    [Fact]
    public void Emergency_account_stop_does_not_kill_a_foreign_port_owner_or_reused_pid()
    {
        var root = Path.Combine(Path.GetTempPath(), "cqyh-foreign-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        var listener = new TcpListener(IPAddress.Loopback, 0);
        try
        {
            listener.Start();
            int port = ((IPEndPoint)listener.LocalEndpoint).Port;
            File.WriteAllText(Path.Combine(root, "runtime-layout.json"), JsonSerializer.Serialize(new {
                ws_endpoint = "127.0.0.1:18701", account_main_port = port, backend_port = 8012,
                account_alias = "127.0.0.1:8001" }));
            File.WriteAllText(Path.Combine(root, "ws-account-process.json"), JsonSerializer.Serialize(new { pid = Environment.ProcessId }));
            var settings = new ConsoleSettings { RuntimeRoot = root };
            Assert.False(AccountServerProcessManager.HasRecordedAccount(settings));
            var result = AccountServerProcessManager.ForceStop(settings);
            Assert.False(result.Ok);
            Assert.Contains("其他进程未结束", result.Message);
            using var client = new TcpClient();
            client.Connect(IPAddress.Loopback, port);
            Assert.True(client.Connected);
        }
        finally { listener.Stop(); Directory.Delete(root, true); }
    }
}

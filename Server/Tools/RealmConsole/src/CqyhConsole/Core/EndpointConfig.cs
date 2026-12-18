using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Text;
using System.Text.Json;
using System.Text.Json.Nodes;
using System.Text.RegularExpressions;

namespace CqyhConsole.Core;

public sealed class EndpointSnapshot
{
    public string PublicIp { get; set; } = "127.0.0.1";
    public int WsPort { get; set; } = 18701;
    public int AccountPort { get; set; } = 8011;
    public int BackendPort { get; set; } = 8012;
    public int NativePort { get; set; } = 8701;
    public string NativeIp { get; set; } = "127.0.0.1";
    public string Source { get; set; } = "";
}

/// <summary>Reads/writes the existing runtime-layout.json (+ optional private appsettings) entry points.</summary>
public static class EndpointConfig
{
    public static EndpointSnapshot Load(ConsoleSettings settings)
    {
        var snap = new EndpointSnapshot { Source = Path.Combine(settings.RuntimeRoot, "runtime-layout.json") };
        var layout = RuntimeLayout.Load(settings);
        if (layout != null)
        {
            SplitHostPort(layout.WsEndpoint, out var ip, out var ws);
            if (!string.IsNullOrWhiteSpace(ip)) snap.PublicIp = ip;
            if (ws > 0) snap.WsPort = ws;
            if (layout.AccountMainPort > 0) snap.AccountPort = layout.AccountMainPort;
            if (layout.BackendPort > 0) snap.BackendPort = layout.BackendPort;
            SplitHostPort(layout.NativeEndpoint, out var nip, out var np);
            if (!string.IsNullOrWhiteSpace(nip)) snap.NativeIp = nip;
            if (np > 0) snap.NativePort = np;
        }
        return snap;
    }

    public static string SuggestIp()
    {
        string? fallback = null;
        try
        {
            foreach (var nic in NetworkInterface.GetAllNetworkInterfaces())
            {
                if (nic.OperationalStatus != OperationalStatus.Up) continue;
                if (nic.NetworkInterfaceType is NetworkInterfaceType.Loopback or NetworkInterfaceType.Tunnel) continue;
                foreach (var addr in nic.GetIPProperties().UnicastAddresses)
                {
                    if (addr.Address.AddressFamily != AddressFamily.InterNetwork) continue;
                    var ip = addr.Address.ToString();
                    if (ip.StartsWith("127.")) continue;
                    // APIPA / link-local often appears "Up" but cannot be bound (WSAEADDRNOTAVAIL 10049).
                    if (ip.StartsWith("169.254.", StringComparison.Ordinal)) { fallback ??= ip; continue; }
                    if (IsLocallyBindable(ip)) return ip;
                    fallback ??= ip;
                }
            }
        }
        catch { }
        return fallback ?? "127.0.0.1";
    }

    /// <summary>
    /// True when the address can be used as a local TcpListener bind target on this machine.
    /// Elastic/public cloud IPs that are not on a NIC return false (SocketException 10049).
    /// </summary>
    public static bool IsLocallyBindable(string host)
    {
        if (string.IsNullOrWhiteSpace(host)) return false;
        host = host.Trim();
        if (DbConfig.IsLoopback(host) || host == "0.0.0.0") return true;
        if (!System.Net.IPAddress.TryParse(host, out var address)) return false;
        if (address.AddressFamily != AddressFamily.InterNetwork) return false;
        try
        {
            var listener = new System.Net.Sockets.TcpListener(new System.Net.IPEndPoint(address, 0));
            listener.Start();
            listener.Stop();
            return true;
        }
        catch (System.Net.Sockets.SocketException) { return false; }
        catch { return false; }
    }

    public static string? BindabilityHint(string host)
    {
        host = (host ?? "").Trim();
        if (host.Length == 0) return "入口 IP 不能为空。";
        if (IsLocallyBindable(host)) return null;
        return "入口 IP " + host + " 当前不能在本机绑定（常见于弹性公网 IP / NAT / 失效的 169.254.*）。" +
               "七职业 ClassAvailability 会监听该 IP 的 WS端口+1；请改成「填网卡探测 IP」得到的本机网卡地址，" +
               "或确保已部署支持 0.0.0.0 回退的 WsAccountServer，并把公网端口映射到本机。";
    }

    /// <summary>Advertised public endpoints are not necessarily addresses assigned to a cloud NIC.</summary>
    public static string GateListenAddress(string publicIp) =>
        System.Net.IPAddress.TryParse(publicIp.Trim(), out var address) && System.Net.IPAddress.IsLoopback(address)
            ? address.ToString() : "0.0.0.0";

    /// <summary>Detect layout / ws-compat.ini / appsettings drift (Gate bind vs account realm).</summary>
    public static string? EndpointSyncHint(ConsoleSettings settings)
    {
        var snap = Load(settings);
        var root = settings.RuntimeRoot;
        var problems = new List<string>();

        var bindHint = BindabilityHint(snap.PublicIp);
        if (bindHint != null && !AccountServerFallback.SupportsAnyFallback(root))
            problems.Add(bindHint);

        var compatPath = Path.Combine(root, "bin", "ws-compat.ini");
        if (File.Exists(compatPath))
        {
            var text = File.ReadAllText(compatPath);
            var ipMatch = Regex.Match(text, @"(?m)^ListenAddress\s*=\s*(.+?)\s*$");
            var portMatch = Regex.Match(text, @"(?m)^ListenPort\s*=\s*(\d+)\s*$");
            var backendMatch = Regex.Match(text, @"(?m)^BackendPort\s*=\s*(\d+)\s*$");
            if (ipMatch.Success)
            {
                var iniIp = ipMatch.Groups[1].Value.Trim();
                if (!string.Equals(iniIp, GateListenAddress(snap.PublicIp), StringComparison.OrdinalIgnoreCase)
                    && !(string.Equals(iniIp, snap.PublicIp, StringComparison.OrdinalIgnoreCase) && IsLocallyBindable(iniIp)))
                    problems.Add("bin/ws-compat.ini ListenAddress=" + iniIp + " 与本机监听地址不一致；应监听 " + GateListenAddress(snap.PublicIp) + "，公网 " + snap.PublicIp + " 只用于玩家公告入口。");
            }
            if (portMatch.Success && int.TryParse(portMatch.Groups[1].Value, out var iniWs) && iniWs != snap.WsPort)
                problems.Add("bin/ws-compat.ini ListenPort=" + iniWs + " 与 runtime-layout WS 端口 " + snap.WsPort + " 不一致。");
            if (backendMatch.Success && int.TryParse(backendMatch.Groups[1].Value, out var iniBackend) && iniBackend != snap.BackendPort)
                problems.Add("bin/ws-compat.ini BackendPort=" + iniBackend + " 与 runtime-layout 票据端口 " + snap.BackendPort + " 不一致。");
        }

        var accountConfig = Path.Combine(root, "private", "appsettings.json");
        if (File.Exists(accountConfig))
        {
            try
            {
                var node = JsonNode.Parse(File.ReadAllText(accountConfig)) as JsonObject;
                if (node?["Servers"] is JsonArray servers)
                {
                    foreach (var item in servers.OfType<JsonObject>())
                    {
                        if (item["Enabled"]?.GetValue<bool?>() is false) continue;
                        var wsEp = item["WsEndpoint"]?.GetValue<string>();
                        var expected = snap.PublicIp + ":" + snap.WsPort;
                        if (!string.IsNullOrWhiteSpace(wsEp) && !string.Equals(wsEp.Trim(), expected, StringComparison.OrdinalIgnoreCase))
                            problems.Add("private/appsettings.json WsEndpoint=" + wsEp + " 与 layout 期望 " + expected + " 不一致。");
                        break;
                    }
                }
            }
            catch { /* best effort */ }
        }

        if (problems.Count == 0) return null;
        var tail = problems.Count == 1
            ? ""
            : " 请点「目录与入口」保存一次，会同步 runtime-layout.json、bin/ws-compat.ini、private/appsettings.json。";
        return string.Join(" ", problems) + tail;
    }

    public static void Apply(ConsoleSettings settings, EndpointSnapshot snap)
    {
        if (string.IsNullOrWhiteSpace(snap.PublicIp)) throw new InvalidOperationException("IP 不能为空");
        if (snap.WsPort is < 1 or > 65535) throw new InvalidOperationException("WS 端口不合法");
        if (snap.AccountPort is < 1 or > 65535) throw new InvalidOperationException("账号端口不合法");

        var layoutPath = Path.Combine(settings.RuntimeRoot, "runtime-layout.json");
        if (!File.Exists(layoutPath))
            throw new FileNotFoundException("缺少 runtime-layout.json，无法写入入口", layoutPath);

        Backup(layoutPath);
        var node = JsonNode.Parse(File.ReadAllText(layoutPath)) as JsonObject
                   ?? throw new InvalidOperationException("runtime-layout.json 不是对象");
        node["ws_endpoint"] = snap.PublicIp + ":" + snap.WsPort;
        node["ws_listen_address"] = GateListenAddress(snap.PublicIp);
        node["account_main_port"] = snap.AccountPort;
        node["backend_port"] = snap.BackendPort;
        node["account_alias"] = "127.0.0.1:8001";
        node["native_endpoint_preserved"] = snap.NativeIp + ":" + snap.NativePort;
        node["account_exe"] = Path.Combine(settings.RuntimeRoot, "account", "WsAccountServer.exe").Replace('\\', '/');
        var accountConfig = Path.Combine(settings.RuntimeRoot, "private", "appsettings.json");
        if (File.Exists(accountConfig))
            node["account_config"] = accountConfig.Replace('\\', '/');
        File.WriteAllText(layoutPath, node.ToJsonString(new JsonSerializerOptions { WriteIndented = true }) + Environment.NewLine, new UTF8Encoding(false));

        if (File.Exists(accountConfig))
            PatchAppSettings(accountConfig, snap);

        PatchWsCompatIni(settings.RuntimeRoot, snap, accountConfig);
    }

    /// <summary>Gate reads ws-compat.ini from runtime/bin (GT cwd). Must match layout + account realm.</summary>
    static void PatchWsCompatIni(string runtimeRoot, EndpointSnapshot snap, string accountConfigPath)
    {
        var path = Path.Combine(runtimeRoot, "bin", "ws-compat.ini");
        if (!Directory.Exists(Path.Combine(runtimeRoot, "bin")))
            return;

        int area = 1, group = 1;
        var backendKey = "";
        if (File.Exists(accountConfigPath))
        {
            var node = JsonNode.Parse(File.ReadAllText(accountConfigPath)) as JsonObject;
            if (node?["Servers"] is JsonArray servers)
            {
                foreach (var item in servers.OfType<JsonObject>())
                {
                    if (item["Enabled"]?.GetValue<bool?>() is false) continue;
                    area = item["AreaId"]?.GetValue<int?>() ?? area;
                    group = item["GroupId"]?.GetValue<int?>() ?? group;
                    backendKey = item["BackendKey"]?.GetValue<string>() ?? backendKey;
                    break;
                }
            }
        }

        if (backendKey.Length < 32)
            throw new InvalidOperationException(
                "无法同步 bin/ws-compat.ini：private/appsettings.json 中缺少 Enabled 区服的 BackendKey（≥32 字符）。");

        if (File.Exists(path))
            Backup(path);
        var existing = File.Exists(path) ? File.ReadAllText(path) : "";
        var newline = existing.Contains("\r\n", StringComparison.Ordinal) ? "\r\n" : Environment.NewLine;
        var values = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase)
        {
            ["Enabled"] = "1", ["ListenAddress"] = GateListenAddress(snap.PublicIp),
            ["ListenPort"] = snap.WsPort.ToString(), ["Area"] = area.ToString(),
            ["Group"] = group.ToString(), ["BackendPort"] = snap.BackendPort.ToString(),
            ["BackendKey"] = backendKey,
        };
        var section = Regex.Match(existing, @"(?ms)^\[WS\][^\r\n]*(?:\r?\n|$)(?<body>.*?)(?=^\[|\z)", RegexOptions.IgnoreCase);
        var body = section.Success ? section.Groups["body"].Value : "OpeningNode=1" + newline + "OpeningDate=2026-11-27" + newline;
        foreach (var (key, value) in values)
        {
            var pattern = @"(?m)^" + Regex.Escape(key) + @"\s*=.*$";
            if (Regex.IsMatch(body, pattern, RegexOptions.IgnoreCase))
                body = Regex.Replace(body, pattern, _ => key + "=" + value, RegexOptions.IgnoreCase);
            else body = body.TrimEnd('\r', '\n') + newline + key + "=" + value + newline;
        }
        var updated = section.Success
            ? existing.Remove(section.Groups["body"].Index, section.Groups["body"].Length).Insert(section.Groups["body"].Index, body)
            : existing.TrimEnd('\r', '\n') + newline + "[WS]" + newline + body;
        File.WriteAllText(path, updated, new UTF8Encoding(false));
    }

    static void PatchAppSettings(string path, EndpointSnapshot snap)
    {
        Backup(path);
        var node = JsonNode.Parse(File.ReadAllText(path)) as JsonObject
                   ?? throw new InvalidOperationException("appsettings.json 不是对象");
        node["Listen"] = "0.0.0.0:" + snap.AccountPort;
        node["BackendListen"] = "http://127.0.0.1:" + snap.BackendPort + "/";
        if (node["Servers"] is JsonArray servers)
        {
            foreach (var item in servers.OfType<JsonObject>())
            {
                item["Endpoint"] = snap.PublicIp + ":" + snap.NativePort;
                item["WsEndpoint"] = snap.PublicIp + ":" + snap.WsPort;
            }
        }
        File.WriteAllText(path, node.ToJsonString(new JsonSerializerOptions { WriteIndented = true }) + Environment.NewLine, new UTF8Encoding(false));
    }

    static void Backup(string path)
    {
        var bak = path + ".bak-" + DateTime.Now.ToString("yyyyMMdd-HHmmss");
        File.Copy(path, bak, overwrite: false);
    }

    static void SplitHostPort(string endpoint, out string host, out int port)
    {
        host = "";
        port = 0;
        if (string.IsNullOrWhiteSpace(endpoint)) return;
        var m = Regex.Match(endpoint.Trim(), @"^(?<host>.+):(?<port>\d+)$");
        if (!m.Success) { host = endpoint.Trim(); return; }
        host = m.Groups["host"].Value;
        int.TryParse(m.Groups["port"].Value, out port);
    }
}

using System.Text;
using System.Text.RegularExpressions;

namespace Wushuang.Launcher.Core;

/// <summary>
/// 读取本启动器 SwvenAdapter/profile.ini；不读取第三方账号缓存。
/// </summary>
public sealed class SwvenHookProfile
{
    private static readonly Regex StartTokenRegex =
        new(@"-start=[A-Za-z0-9+/=]+", RegexOptions.CultureInvariant);

    public string GameRelativePath { get; private init; } = "";
    public string InjectDllRelative { get; private init; } = "";
    public string ArgsTemplate { get; private init; } = "";
    public bool SoftwareLogoFallback { get; private init; }
    public IReadOnlyDictionary<string, string> InjectEnvironment { get; private init; }
        = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);

    public static bool TryLoad(string clientRoot, out SwvenHookProfile profile, string? componentRoot = null)
    {
        profile = null!;
        if (string.IsNullOrWhiteSpace(clientRoot))
            return false;

        var runtime = Path.GetFullPath(componentRoot ?? AppContext.BaseDirectory);
        var path = Path.Combine(runtime, "profile.ini");
        if (!File.Exists(path))
            return false;

        try
        {
            var text = File.ReadAllText(path, Encoding.UTF8);
            var sections = ParseIni(text);
            if (!sections.TryGetValue("Game", out var game))
                return false;

            var relGame = game.GetValueOrDefault("path", "").Trim();
            var inject = game.GetValueOrDefault("inject_dll", "").Trim();
            var args = game.GetValueOrDefault("args", "").Trim();
            if (relGame.Length == 0 || inject.Length == 0 || args.Length == 0)
                return false;
            if (StartTokenRegex.Matches(args).Count != 2)
                return false;

            var env = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            if (sections.TryGetValue("InjectEnvironment", out var injectSec))
            {
                foreach (var k in new[] { "MSHOOK_AFD_TARGET", "MSHOOK_AFD_TARGET_PORT", "HOOKDLL_REGION_NAME" })
                    if (injectSec.TryGetValue(k, out var v)) env[k] = v;
            }

            profile = new SwvenHookProfile
            {
                GameRelativePath = relGame.Replace('/', '\\'),
                InjectDllRelative = Path.GetFullPath(Path.Combine(runtime, inject)),
                ArgsTemplate = args,
                InjectEnvironment = env,
                SoftwareLogoFallback = sections.TryGetValue("Video", out var video) && video.GetValueOrDefault("SoftwareLogoFallback", "false").Equals("true", StringComparison.OrdinalIgnoreCase)
            };
            return IsWithin(clientRoot, relGame) && IsWithin(runtime, inject)
                && inject.Replace('\\', '/').StartsWith("components/", StringComparison.OrdinalIgnoreCase)
                && File.Exists(Path.Combine(clientRoot, relGame)) && File.Exists(Path.Combine(runtime, inject));
        }
        catch
        {
            return false;
        }
    }

    public string BuildCommandLine(GameServer server, string gameTicket) =>
        SwvenZcodeLaunchArgs.Build(ArgsTemplate, server, gameTicket);

    public Dictionary<string, string> BuildInjectEnvironment(GameServer server, string gameTicket)
    {
        var host = server.Endpoint.Host;
        var hookPort = server.HookPort;
        var display = server.DisplayName.Trim();
        if (display.Length == 0)
            display = server.Name.Trim();

        var map = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        foreach (var (k, v) in InjectEnvironment)
        {
            map[k] = v
                .Replace("{gameTicket}", gameTicket ?? "", StringComparison.Ordinal)
                .Replace("{region.display_name}", display, StringComparison.Ordinal)
                .Replace("{region.hook_dst_ip}", host, StringComparison.Ordinal)
                .Replace("{region.hook_dst_port}", hookPort.ToString(), StringComparison.Ordinal);
        }
        if (!map.ContainsKey("MSHOOK_AFD_TARGET"))
            map["MSHOOK_AFD_TARGET"] = host;
        if (!map.ContainsKey("MSHOOK_AFD_TARGET_PORT"))
            map["MSHOOK_AFD_TARGET_PORT"] = hookPort.ToString();
        if (!map.ContainsKey("HOOKDLL_REGION_NAME"))
            map["HOOKDLL_REGION_NAME"] = display;

        map["CQYH_SWVEN_SOFTWARE_LOGO"] = SoftwareLogoFallback ? "1" : "0";
        return map;
    }

    private static bool IsWithin(string root, string relative) {
        if (Path.IsPathRooted(relative)) return false;
        var prefix = Path.GetFullPath(root).TrimEnd(Path.DirectorySeparatorChar) + Path.DirectorySeparatorChar;
        return Path.GetFullPath(Path.Combine(root, relative)).StartsWith(prefix, StringComparison.OrdinalIgnoreCase);
    }

    private static Dictionary<string, Dictionary<string, string>> ParseIni(string text)
    {
        var result = new Dictionary<string, Dictionary<string, string>>(StringComparer.OrdinalIgnoreCase);
        string section = "";
        foreach (var raw in text.Split('\n'))
        {
            var line = raw.Trim().TrimStart('\ufeff');
            if (line.Length == 0 || line.StartsWith(';') || line.StartsWith('#'))
                continue;
            if (line.StartsWith('[') && line.EndsWith(']'))
            {
                section = line[1..^1].Trim();
                if (!result.ContainsKey(section))
                    result[section] = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
                continue;
            }

            var eq = line.IndexOf('=');
            if (eq <= 0 || section.Length == 0)
                continue;
            result[section][line[..eq].Trim()] = line[(eq + 1)..].Trim();
        }

        return result;
    }
}
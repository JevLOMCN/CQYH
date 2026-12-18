using System.Diagnostics;
using System.Text;
using System.Text.RegularExpressions;

namespace Wushuang.Launcher.Core;

/// <summary>把当前区服写入客户端 launcher.ini，供 CEF 私服启动器使用。</summary>
public static class SwvenLauncherIniWriter
{
    public static void SyncServer(string clientRoot, GameServer server, string gameTicket, Action<string>? writeLog = null)
    {
        if (!SwvenHookProfile.TryLoad(clientRoot, out var profile))
            throw new InvalidDataException("未找到 launcher.ini。");

        // 勿覆盖 CEF 模板 launcher.ini（含 {gameTicket}/{region.*}）；联调配置写入独立文件
        var path = Path.Combine(clientRoot, "launcher.ini.retro");
        var seed = Path.Combine(clientRoot, "launcher.ini");
        if (File.Exists(path))
            seed = path;
        else if (!File.Exists(seed))
            throw new FileNotFoundException("未找到 launcher.ini。");

        var text = File.ReadAllText(seed, Encoding.UTF8);
        var args = profile.BuildCommandLine(server, gameTicket ?? "");
        var env = profile.BuildInjectEnvironment(server, gameTicket ?? "");

        text = Regex.Replace(
            text,
            @"(?m)^args=.*$",
            "args=" + args,
            RegexOptions.CultureInvariant);

        foreach (var (k, v) in env)
        {
            var pattern = $@"(?m)^{Regex.Escape(k)}=.*$";
            if (Regex.IsMatch(text, pattern))
                text = Regex.Replace(text, pattern, $"{k}={v}", RegexOptions.CultureInvariant);
        }

        File.WriteAllText(path, text, new UTF8Encoding(false));
        writeLog?.Invoke("已写入 launcher.ini.retro（CEF 用 launcher.ini 模板未改）。");
    }

    public static Process StartCefLauncher(string clientRoot, Action<string>? log = null)
    {
        var launcher = Path.Combine(Path.GetFullPath(clientRoot), "Launcher.exe");
        if (!File.Exists(launcher))
            throw new FileNotFoundException("未找到客户端 Launcher.exe。", launcher);

        log?.Invoke("正在打开客户端自带启动器（请在内登录后点击「开始游戏」）…");
        return Process.Start(new ProcessStartInfo(launcher)
        {
            WorkingDirectory = Path.GetFullPath(clientRoot),
            UseShellExecute = true,
            Verb = "runas"
        }) ?? throw new IOException("无法启动 Launcher.exe。");
    }
}
using System.Diagnostics;
using System.Text.Json;

namespace Wushuang.Launcher.Core;

public static class SwvenHookLiftHost
{
    private const string LiftDirName = "SwvenHookLift";
    private const string LiftExeName = "Launcher.exe";

    public static bool IsLiftWorkerProcess
    {
        get
        {
            var path = Environment.ProcessPath ?? "";
            return path.Contains(LiftDirName, StringComparison.OrdinalIgnoreCase)
                   && Path.GetFileName(path).Equals(LiftExeName, StringComparison.OrdinalIgnoreCase);
        }
    }

    public static string EnsureLiftLauncher(string launcherInstallDir, Action<string>? log = null)
    {
        var liftSource = Path.Combine(launcherInstallDir, LiftExeName);
        if (!File.Exists(liftSource))
            liftSource = Path.Combine(launcherInstallDir, "SwvenHookLift.exe");
        if (!File.Exists(liftSource))
            throw new FileNotFoundException("未找到 SwvenHookLift（Launcher.exe），请重新发布登录器。", liftSource);

        var liftDir = Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
            "CQYHLauncher",
            LiftDirName);
        Directory.CreateDirectory(liftDir);

        var dest = Path.Combine(liftDir, LiftExeName);
        File.Copy(liftSource, dest, overwrite: true);
        log?.Invoke($"Swven 提权启动器：{dest}");
        return dest;
    }

    public static Process StartLiftedGame(
        string liftLauncherPath,
        string clientRoot,
        GameServer server,
        string documentsFolder,
        string ticket,
        Action<string>? log = null)
    {
        var jobPath = Path.Combine(Path.GetTempPath(), "swven-launch-" + Guid.NewGuid().ToString("N") + ".json");
        var job = new System.Text.Json.Nodes.JsonObject
        {
            ["ClientRoot"] = Path.GetFullPath(clientRoot),
            ["DocumentsFolder"] = documentsFolder,
            ["DisplayName"] = server.DisplayName,
            ["Host"] = server.Endpoint.Host,
            ["Port"] = server.Endpoint.Port,
            ["HookPort"] = server.HookPort,
            ["TicketPort"] = server.TicketPort,
            ["AreaId"] = server.AreaId,
            ["Group"] = server.ServerGroup,
            ["Ticket"] = ticket ?? ""
        };
        File.WriteAllText(jobPath, job.ToJsonString());

        var psi = new System.Diagnostics.ProcessStartInfo(liftLauncherPath)
        {
            Arguments = "\"" + jobPath + "\"",
            WorkingDirectory = Path.GetFullPath(clientRoot),
            UseShellExecute = true,
            Verb = "runas"
        };
        log?.Invoke("正在提权并以 Launcher 进程名启动游戏 …");
        return System.Diagnostics.Process.Start(psi)
               ?? throw new IOException("无法启动 SwvenHookLift。");
    }
}
using System.ComponentModel;
using System.Diagnostics;
using System.Security.Cryptography;

namespace Wushuang.Launcher;

internal static class VcRuntime
{
    private const string Digest = "7ACA0477C32519E54D888102ECF02495C8C05F83D61858A73BF75958DDC29835";
    private const string Resource = "Launcher.VC.x64";
    private const string Reboot = "请先保存工作，手动重启电脑，再打开登录器登录游戏。";
    private static bool restartAdvised;
    internal static bool Supported(Version? version) =>
        version != null && version.Major == 14 && version.Minor >= 43;

    internal static string Check(string directory)
    {
        var issues = new List<string>();
        foreach (var name in new[] { "msvcp140.dll", "vcruntime140.dll", "vcruntime140_1.dll" })
        {
            try
            {
                var path = Path.Combine(directory, name);
                if (!File.Exists(path)) { issues.Add(name + " 未找到"); continue; }
                var info = FileVersionInfo.GetVersionInfo(path);
                var version = new Version(info.FileMajorPart, info.FileMinorPart, info.FileBuildPart, info.FilePrivatePart);
                if (!Supported(version)) issues.Add(name + "  " + version);
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or Win32Exception or ArgumentException)
            { issues.Add(name + " 无法读取版本"); }
        }
        return string.Join("\r\n", issues);
    }

    internal static void Verify(Stream stream)
    {
        if (Convert.ToHexString(SHA256.HashData(stream)) != Digest)
            throw new InvalidDataException("内置安装包校验失败，请重新获取完整登录器。");
    }

    internal static async Task ExtractAsync(string file, CancellationToken ct)
    {
        using var source = typeof(VcRuntime).Assembly.GetManifestResourceStream(Resource)
            ?? throw new InvalidDataException("缺少内置运行库安装包，请重新获取完整登录器。");
        using var target = new FileStream(file, FileMode.CreateNew, FileAccess.Write, FileShare.None, 81920, true);
        try { await source.CopyToAsync(target, ct); }
        catch { target.Dispose(); File.Delete(file); throw; }
    }

    internal static string Result(int code, bool ready)
    {
        if (code is 3010 or 1641 || (ready && (code == 0 || (code & 0xffff) == 1638))) return Reboot;
        if (code is 1602 or 1223 || (code & 0xffff) is 1602 or 1223)
            return "已取消安装。下次点击「进入游戏」时可继续安装。";
        if (code is 0 or 1638 || (code & 0xffff) == 1638)
            return "系统中仍有运行库组件需要更新。请重启电脑后重试，若仍有提示，请在微软安装程序中选择「修复」。";
        return $"安装未完成（0x{code:X8}）。请重启电脑后重试，或将此提示截图发给客服。";
    }

    public static async Task<bool> EnsureAsync(Form owner, Action<string> log, CancellationToken ct)
    {
        ct.ThrowIfCancellationRequested();
        if (restartAdvised)
        {
            MessageBox.Show(owner, Reboot, "运行库安装完成", MessageBoxButtons.OK, MessageBoxIcon.Information);
            return false;
        }
        string details = Check(Environment.SystemDirectory);
        if (details.Length == 0) return true;
        log("需要更新 Microsoft Visual C++ x64 运行库。\r\n" + details);
        var install = new TaskDialogButton("立即安装");
        var later = new TaskDialogButton("稍后再说");
        var page = new TaskDialogPage
        {
            Caption = "游戏启动准备",
            Heading = "还需更新一个游戏组件",
            Text = "游戏需要 Microsoft Visual C++ x64 运行库 14.43 或更高的 v14 版本。当前组件缺失或版本过低，游戏可能闪退。\r\n\r\n"
                + details + "\r\n\r\n已内置微软官方 14.52 安装包，无需另行下载。请按提示安装或修复，完成后手动重启电脑再登录。不会自动重启。",
            Icon = TaskDialogIcon.Information, AllowCancel = true,
            Buttons = { install, later }, DefaultButton = install
        };
        if (TaskDialog.ShowDialog(owner, page) != install)
        {
            log("已暂缓安装，本次未启动游戏。");
            return false;
        }

        string? dir = null;
        string? file = null;
        bool extracted = false;
        string message;
        try
        {
            dir = Directory.CreateTempSubdirectory("CQYH-VC-").FullName;
            file = Path.Combine(dir, "VC_redist.x64.exe");
            log("正在校验并打开微软安装程序，请按提示操作。");
            await ExtractAsync(file, ct);
            extracted = true;
            using var guard = File.Open(file, FileMode.Open, FileAccess.Read, FileShare.Read);
            Verify(guard);
            ct.ThrowIfCancellationRequested();
            using var process = Process.Start(new ProcessStartInfo(file, "/install /norestart")
                { UseShellExecute = true, WorkingDirectory = dir })
                ?? throw new IOException("无法打开微软安装程序。");
            // Never interrupt the system installer or start a game during the update.
            await process.WaitForExitAsync();
            var code = process.ExitCode;
            log($"微软安装程序退出码 0x{code:X8}。");
            message = Result(code, Check(Environment.SystemDirectory).Length == 0);
            restartAdvised = message == Reboot;
        }
        catch (Win32Exception ex) when (ex.NativeErrorCode == 1223) { message = Result(1223, false); }
        catch (Exception ex) when (ex is IOException or InvalidDataException or Win32Exception or UnauthorizedAccessException or CryptographicException)
        { message = "无法打开或校验微软安装包，请重新获取完整登录器或联系客服。"; }
        finally
        {
            try
            {
                if (extracted && file != null) File.Delete(file);
                if (dir != null) Directory.Delete(dir, false);
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
            { log("临时安装文件仍被占用，已保留。"); }
        }
        log(message);
        MessageBox.Show(owner, message, restartAdvised ? "运行库安装完成" : "游戏启动准备",
            MessageBoxButtons.OK, MessageBoxIcon.Information);
        return false;
    }
}


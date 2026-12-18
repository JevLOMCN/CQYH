using System.Reflection;
using System.Runtime.InteropServices;

namespace Wushuang.Launcher;

internal static class DesktopShortcut
{
    public static void EnsureCurrentLauncher()
    {
        try
        {
            var target = Environment.ProcessPath;
            if (string.IsNullOrWhiteSpace(target) || !File.Exists(target))
                return;

            var name = ReleaseConfiguration.LauncherName;
            if (string.IsNullOrWhiteSpace(name))
                name = Path.GetFileNameWithoutExtension(target);

            Ensure(name.Trim(), Path.GetFullPath(target));
        }
        catch
        {
            // 快捷方式失败不影响登录器启动
        }
    }

    public static void Ensure(string name, string targetPath)
    {
        var desktop = Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory);
        if (string.IsNullOrWhiteSpace(desktop))
            return;

        Directory.CreateDirectory(desktop);
        var linkPath = Path.Combine(desktop, SanitizeFileName(name) + ".lnk");
        var workDir = Path.GetDirectoryName(targetPath) ?? "";

        var shellType = Type.GetTypeFromProgID("WScript.Shell");
        if (shellType is null)
            return;

        object? shell = null;
        object? shortcut = null;
        try
        {
            shell = Activator.CreateInstance(shellType)
                    ?? throw new InvalidOperationException("无法创建 WScript.Shell。");
            shortcut = shellType.InvokeMember(
                "CreateShortcut",
                BindingFlags.InvokeMethod,
                null,
                shell,
                [linkPath]);
            if (shortcut is null)
                return;

            Set(shortcut, "TargetPath", targetPath);
            Set(shortcut, "WorkingDirectory", workDir);
            Set(shortcut, "IconLocation", targetPath + ",0");
            Set(shortcut, "Description", name);
            Set(shortcut, "WindowStyle", 1);
            shortcut.GetType().InvokeMember("Save", BindingFlags.InvokeMethod, null, shortcut, null);
        }
        finally
        {
            if (shortcut is not null && Marshal.IsComObject(shortcut))
                Marshal.FinalReleaseComObject(shortcut);
            if (shell is not null && Marshal.IsComObject(shell))
                Marshal.FinalReleaseComObject(shell);
        }
    }

    private static void Set(object comObject, string property, object value) =>
        comObject.GetType().InvokeMember(property, BindingFlags.SetProperty, null, comObject, [value]);

    private static string SanitizeFileName(string name)
    {
        foreach (var c in Path.GetInvalidFileNameChars())
            name = name.Replace(c, '_');
        name = name.Trim().TrimEnd('.');
        return string.IsNullOrWhiteSpace(name) ? "Launcher" : name;
    }
}

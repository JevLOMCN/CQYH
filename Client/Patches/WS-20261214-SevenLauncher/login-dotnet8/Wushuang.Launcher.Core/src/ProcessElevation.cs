namespace Wushuang.Launcher.Core;

internal static class ProcessElevation
{
    public static bool IsAdministrator()
    {
        if (!OperatingSystem.IsWindows())
            return false;
        try
        {
            using var identity = System.Security.Principal.WindowsIdentity.GetCurrent();
            return new System.Security.Principal.WindowsPrincipal(identity)
                .IsInRole(System.Security.Principal.WindowsBuiltInRole.Administrator);
        }
        catch
        {
            return false;
        }
    }
}
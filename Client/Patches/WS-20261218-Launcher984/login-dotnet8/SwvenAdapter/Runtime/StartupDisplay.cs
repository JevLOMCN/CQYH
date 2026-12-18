using System.Runtime.InteropServices;

namespace OwnedSwvenStartup;

internal static class StartupDisplay
{
    internal const string SafeWindow = " -windowed -ResX=1280 -ResY=720";
    [StructLayout(LayoutKind.Sequential)]
    private struct Rect { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll")] private static extern int GetSystemMetrics(int index);
    [DllImport("user32.dll")] private static extern bool SystemParametersInfoW(uint action, uint param, out Rect rect, uint flags);
    [DllImport("user32.dll")] private static extern bool AdjustWindowRectEx(ref Rect rect, uint style, bool menu, uint extendedStyle);
    [DllImport("user32.dll")] private static extern IntPtr SetThreadDpiAwarenessContext(IntPtr context);

    internal static string Select(string ini, int width, int height, int usableWidth, int usableHeight)
    {
        int x=0, y=0;
        bool active=false, fullscreen=false;
        foreach (string raw in ini.TrimStart('\uFEFF').Split('\n'))
        {
            string line=raw.Trim();
            if (line.StartsWith('['))
                active=line.Equals("[SystemSettings]",StringComparison.OrdinalIgnoreCase);
            if (!active) continue;
            var parts=line.Split('=',2,StringSplitOptions.TrimEntries);
            if (parts.Length!=2) continue;
            switch (parts[0].ToUpperInvariant())
            {
                case "RESX": int.TryParse(parts[1],out x); break;
                case "RESY": int.TryParse(parts[1],out y); break;
                case "FULLSCREEN": fullscreen=parts[1]=="1" || parts[1].Equals("True",StringComparison.OrdinalIgnoreCase); break;
            }
        }
        if (x<1280 || y<720 || x>width || y>height) return SafeWindow;
        return !fullscreen && (x>usableWidth || y>usableHeight) ? SafeWindow : "";
    }

    internal static string ForLaunch(string myGames, byte[] key)
    {
        const string name="MMOSystemSettings.ini";
        var file=new FileInfo(Path.Combine(myGames,StartupUserProfile.FolderName,"MMOGame","Config",name));
        try
        {
            if(!file.Exists || file.Length is 0 or > 8388608 || file.Attributes.HasFlag(FileAttributes.ReparsePoint))
                return SafeWindow;
            string ini=StartupUserProfile.ReadProfile(File.ReadAllBytes(file.FullName),name,key).Text;
            // Measure physical pixels even when the launcher uses Windows DPI virtualization.
            IntPtr prior=IntPtr.Zero;
            try
            {
                try { prior=SetThreadDpiAwarenessContext(new IntPtr(-3)); }
                catch(EntryPointNotFoundException) { }
                if(!SystemParametersInfoW(0x30,0,out Rect work,0)) return SafeWindow;
                Rect frame=default;
                if(!AdjustWindowRectEx(ref frame,0x00CF0000,false,0)) return SafeWindow;
                return Select(ini,GetSystemMetrics(0),GetSystemMetrics(1),
                    work.Right-work.Left-(frame.Right-frame.Left),work.Bottom-work.Top-(frame.Bottom-frame.Top));
            }
            finally { if(prior!=IntPtr.Zero) SetThreadDpiAwarenessContext(prior); }
        }
        catch(Exception e) when(e is InvalidDataException or IOException or UnauthorizedAccessException)
        {
            return SafeWindow;
        }
    }
}

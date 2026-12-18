using System.ComponentModel;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Text;

namespace Wushuang.Launcher.Core;

internal static class HookModuleVerifier
{
    public static bool TryFindModule(int processId, string moduleFileName, out string? loadedPath)
    {
        loadedPath = null;
        // EnumProcessModules / GetModuleFileNameEx 需要查询与读内存，仅 QUERY_LIMITED 会误报未加载
        const uint access = 0x0410; // PROCESS_QUERY_INFORMATION | PROCESS_VM_READ
        var h = OpenProcess(access, false, (uint)processId);
        if (h == IntPtr.Zero)
            return false;

        try
        {
            var needed = 0;
            _ = EnumProcessModules(h, null, 0, out needed);
            if (needed <= 0)
                return false;

            var count = needed / IntPtr.Size;
            var modules = new IntPtr[count];
            if (!EnumProcessModules(h, modules, modules.Length * IntPtr.Size, out needed))
                return false;

            var sb = new StringBuilder(520);
            foreach (var mod in modules)
            {
                sb.Clear();
                if (GetModuleFileNameEx(h, mod, sb, sb.Capacity) == 0)
                    continue;
                var path = sb.ToString();
                if (Path.GetFileName(path).Equals(moduleFileName, StringComparison.OrdinalIgnoreCase))
                {
                    loadedPath = path;
                    return true;
                }
            }

            return false;
        }
        finally
        {
            CloseHandle(h);
        }
    }

    [DllImport("psapi.dll", SetLastError = true)]
    private static extern bool EnumProcessModules(IntPtr hProcess, IntPtr[]? lphModule, int cb, out int lpcbNeeded);

    [DllImport("psapi.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern uint GetModuleFileNameEx(IntPtr hProcess, IntPtr hModule, StringBuilder lpFilename, int nSize);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern IntPtr OpenProcess(uint dwDesiredAccess, bool bInheritHandle, uint dwProcessId);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool CloseHandle(IntPtr hObject);
}
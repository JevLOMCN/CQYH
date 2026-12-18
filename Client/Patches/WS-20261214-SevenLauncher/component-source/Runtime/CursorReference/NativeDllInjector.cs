using System.ComponentModel;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Text;

namespace Wushuang.Launcher.Core;

internal static class NativeDllInjector
{
    private const uint CreateSuspended = 0x00000004;
    private const uint CreateUnicodeEnvironment = 0x00000400;

    public static Process StartWithDllInjection(
        string application,
        string? commandLine,
        string workingDirectory,
        string dllFullPath,
        IReadOnlyDictionary<string, string>? environment) =>
        StartWithDllInjection(application, commandLine, workingDirectory, new[] { dllFullPath }, environment);

    public static Process StartWithDllInjection(
        string application,
        string? commandLine,
        string workingDirectory,
        IReadOnlyList<string> dllFullPaths,
        IReadOnlyDictionary<string, string>? environment)
    {
        if (dllFullPaths.Count == 0)
            throw new ArgumentException("至少需要一个注入 DLL。");

        foreach (var path in dllFullPaths)
        {
            if (!File.Exists(path))
                throw new FileNotFoundException("注入 DLL 不存在。", path);
        }

        application = Path.GetFullPath(application);
        workingDirectory = Path.GetFullPath(workingDirectory);

        static string ResolveLoadName(string dllFullPath) =>
            Path.GetFullPath(dllFullPath);

        var envBlock = BuildEnvironmentBlock(environment);
        try
        {
            var cmdBuffer = new StringBuilder(commandLine ?? application, 32_768);
            var si = new STARTUPINFOW { cb = (uint)Marshal.SizeOf<STARTUPINFOW>() };
            var flags = CreateSuspended | (envBlock != IntPtr.Zero ? CreateUnicodeEnvironment : 0);
            if (!CreateProcessW(
                    application,
                    cmdBuffer,
                    IntPtr.Zero,
                    IntPtr.Zero,
                    false,
                    flags,
                    envBlock,
                    workingDirectory,
                    ref si,
                    out var pi))
            {
                var err = Marshal.GetLastWin32Error();
                if (err == 740)
                    throw new Win32Exception(err, "创建游戏进程需要管理员权限，请以管理员运行登录器。");
                throw new Win32Exception(err, "CreateProcess 失败。");
            }

            try
            {
                foreach (var dll in dllFullPaths)
                {
                    var loadName = ResolveLoadName(dll);
                    var module = InjectDll(pi.hProcess, loadName);
                    if (module == IntPtr.Zero)
                        throw new Win32Exception(Marshal.GetLastWin32Error(), $"{Path.GetFileName(dll)} 注入失败。");
                }
                if (ResumeThread(pi.hThread) == unchecked((uint)-1))
                    throw new Win32Exception(Marshal.GetLastWin32Error(), "ResumeThread 失败。");
            }
            catch
            {
                TerminateProcess(pi.hProcess, 1);
                throw;
            }
            finally
            {
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);
            }

            return Process.GetProcessById((int)pi.dwProcessId);
        }
        finally
        {
            if (envBlock != IntPtr.Zero)
                Marshal.FreeHGlobal(envBlock);
        }
    }

    private static IntPtr InjectDll(IntPtr processHandle, string dllLoadName)
    {
        var pathBytes = Encoding.Unicode.GetBytes(dllLoadName + "\0");
        var remote = VirtualAllocEx(
            processHandle,
            IntPtr.Zero,
            (nuint)pathBytes.Length,
            0x3000, // MEM_COMMIT | MEM_RESERVE
            0x04); // PAGE_READWRITE
        if (remote == IntPtr.Zero)
            throw new Win32Exception(Marshal.GetLastWin32Error(), "VirtualAllocEx 失败。");

        if (!WriteProcessMemory(processHandle, remote, pathBytes, (nuint)pathBytes.Length, out _))
            throw new Win32Exception(Marshal.GetLastWin32Error(), "WriteProcessMemory 失败。");

        var loadLibrary = GetProcAddress(GetModuleHandleW("kernel32.dll"), "LoadLibraryW");
        if (loadLibrary == IntPtr.Zero)
            throw new Win32Exception(Marshal.GetLastWin32Error(), "GetProcAddress(LoadLibraryW) 失败。");

        var thread = CreateRemoteThread(
            processHandle,
            IntPtr.Zero,
            0,
            loadLibrary,
            remote,
            0,
            out _);
        if (thread == IntPtr.Zero)
            throw new Win32Exception(Marshal.GetLastWin32Error(), "CreateRemoteThread 失败。");

        WaitForSingleObject(thread, 30_000);
        if (!GetExitCodeThread(thread, out var exit) || exit == 0)
        {
            CloseHandle(thread);
            return IntPtr.Zero;
        }

        CloseHandle(thread);
        return (IntPtr)exit;
    }

    private static IntPtr BuildEnvironmentBlock(IReadOnlyDictionary<string, string>? extra)
    {
        if (extra is null || extra.Count == 0)
            return IntPtr.Zero;

        var merged = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        foreach (System.Collections.DictionaryEntry entry in Environment.GetEnvironmentVariables())
        {
            if (entry.Key is string k && entry.Value is string v)
                merged[k] = v;
        }

        foreach (var (k, v) in extra)
            merged[k] = v;

        var ordered = merged.OrderBy(static kv => kv.Key, StringComparer.OrdinalIgnoreCase).ToList();
        var sb = new StringBuilder();
        foreach (var (k, v) in ordered)
            sb.Append(k).Append('=').Append(v).Append('\0');
        sb.Append('\0');

        var bytes = Encoding.Unicode.GetBytes(sb.ToString());
        var ptr = Marshal.AllocHGlobal(bytes.Length);
        Marshal.Copy(bytes, 0, ptr, bytes.Length);
        return ptr;
    }

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    private struct STARTUPINFOW
    {
        public uint cb;
        public string? lpReserved;
        public string? lpDesktop;
        public string? lpTitle;
        public uint dwX;
        public uint dwY;
        public uint dwXSize;
        public uint dwYSize;
        public uint dwXCountChars;
        public uint dwYCountChars;
        public uint dwFillAttribute;
        public uint dwFlags;
        public ushort wShowWindow;
        public ushort cbReserved2;
        public IntPtr lpReserved2;
        public IntPtr hStdInput;
        public IntPtr hStdOutput;
        public IntPtr hStdError;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct PROCESS_INFORMATION
    {
        public IntPtr hProcess;
        public IntPtr hThread;
        public uint dwProcessId;
        public uint dwThreadId;
    }

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern bool CreateProcessW(
        string? lpApplicationName,
        StringBuilder lpCommandLine,
        IntPtr lpProcessAttributes,
        IntPtr lpThreadAttributes,
        bool bInheritHandles,
        uint dwCreationFlags,
        IntPtr lpEnvironment,
        string? lpCurrentDirectory,
        ref STARTUPINFOW lpStartupInfo,
        out PROCESS_INFORMATION lpProcessInformation);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern IntPtr VirtualAllocEx(
        IntPtr hProcess,
        IntPtr lpAddress,
        nuint dwSize,
        uint flAllocationType,
        uint flProtect);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool WriteProcessMemory(
        IntPtr hProcess,
        IntPtr lpBaseAddress,
        byte[] lpBuffer,
        nuint nSize,
        out nuint lpNumberOfBytesWritten);

    [DllImport("kernel32.dll", CharSet = CharSet.Ansi, SetLastError = true)]
    private static extern IntPtr GetProcAddress(IntPtr hModule, string procName);

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern IntPtr GetModuleHandleW(string lpModuleName);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern IntPtr CreateRemoteThread(
        IntPtr hProcess,
        IntPtr lpThreadAttributes,
        nuint dwStackSize,
        IntPtr lpStartAddress,
        IntPtr lpParameter,
        uint dwCreationFlags,
        out uint lpThreadId);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern uint ResumeThread(IntPtr hThread);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool GetExitCodeThread(IntPtr hThread, out uint lpExitCode);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern uint WaitForSingleObject(IntPtr hHandle, uint dwMilliseconds);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool TerminateProcess(IntPtr hProcess, uint uExitCode);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool CloseHandle(IntPtr hObject);
}
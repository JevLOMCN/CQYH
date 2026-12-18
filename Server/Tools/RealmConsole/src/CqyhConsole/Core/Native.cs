using System.Runtime.InteropServices;
using System.Text;

namespace CqyhConsole.Core;

public readonly record struct ProcessIdentity(string Path, ulong Created);

/// <summary>Read-only process and TCP queries. Nothing here signals, opens connections to, or terminates anything.</summary>
public static class Native
{
    [DllImport("ntdll.dll")]
    static extern int NtQueryInformationProcess(IntPtr process,int infoClass,IntPtr buffer,uint length,out uint required);
    [StructLayout(LayoutKind.Sequential)]
    struct UnicodeString { public ushort Length, MaximumLength; public IntPtr Buffer; }
    [DllImport("shell32.dll",SetLastError=true,CharSet=CharSet.Unicode)]
    static extern IntPtr CommandLineToArgvW(string commandLine,out int count);
    [DllImport("kernel32.dll")]
    static extern IntPtr LocalFree(IntPtr memory);

    public static string? CommandLine(int pid)
    {
        var handle=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,false,pid);if(handle==IntPtr.Zero)return null;
        IntPtr memory=IntPtr.Zero;
        try{
            NtQueryInformationProcess(handle,60,IntPtr.Zero,0,out var size);
            if(size<Marshal.SizeOf<UnicodeString>()||size>1024*1024)return null;
            memory=Marshal.AllocHGlobal((int)size);
            if(NtQueryInformationProcess(handle,60,memory,size,out _)!=0)return null;
            var text=Marshal.PtrToStructure<UnicodeString>(memory);long offset=text.Buffer.ToInt64()-memory.ToInt64();
            if(offset<0||offset+text.Length>size||text.Length%2!=0)return null;
            return Marshal.PtrToStringUni(text.Buffer,text.Length/2);
        }finally{if(memory!=IntPtr.Zero)Marshal.FreeHGlobal(memory);CloseHandle(handle);}
    }
    public static string[] Arguments(string commandLine)
    {
        if(string.IsNullOrWhiteSpace(commandLine))return Array.Empty<string>();
        var memory=CommandLineToArgvW(commandLine,out var count);if(memory==IntPtr.Zero)return Array.Empty<string>();
        try{return Enumerable.Range(0,count).Select(i=>Marshal.PtrToStringUni(Marshal.ReadIntPtr(memory,i*IntPtr.Size))??"").ToArray();}
        finally{LocalFree(memory);}
    }
    const uint PROCESS_QUERY_LIMITED_INFORMATION = 0x1000;
    const uint STILL_ACTIVE = 259;

    [DllImport("kernel32.dll", SetLastError = true)]
    static extern IntPtr OpenProcess(uint access, bool inherit, int pid);

    [DllImport("kernel32.dll")]
    static extern bool CloseHandle(IntPtr handle);

    [DllImport("kernel32.dll", SetLastError = true)]
    static extern bool GetExitCodeProcess(IntPtr process, out uint exitCode);

    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    static extern bool QueryFullProcessImageNameW(IntPtr process, uint flags, StringBuilder name, ref uint size);

    [DllImport("kernel32.dll", SetLastError = true)]
    static extern bool GetProcessTimes(IntPtr process, out ulong creation, out ulong exit, out ulong kernel, out ulong user);

    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    static extern IntPtr CreateFileW(string name, uint access, uint share, IntPtr security, uint disposition, uint flags, IntPtr template);

    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    static extern uint GetFinalPathNameByHandleW(IntPtr file, StringBuilder path, uint size, uint flags);

    [DllImport("iphlpapi.dll", SetLastError = true)]
    static extern uint GetExtendedTcpTable(IntPtr table, ref int size, bool order, int af, int tableClass, uint reserved);

    public static ProcessIdentity? Identity(int pid)
    {
        if (pid <= 0) return null;
        var handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, false, pid);
        if (handle == IntPtr.Zero) return null;
        try
        {
            if (!GetExitCodeProcess(handle, out var code) || code != STILL_ACTIVE) return null;
            var buffer = new StringBuilder(32768);
            uint size = (uint)buffer.Capacity;
            string? path = null;
            if (QueryFullProcessImageNameW(handle, 0, buffer, ref size))
                path = buffer.ToString();
            else
            {
                try { path = System.Diagnostics.Process.GetProcessById(pid).MainModule?.FileName; }
                catch { }
            }
            if (string.IsNullOrEmpty(path)) return null;
            if (!GetProcessTimes(handle, out var created, out _, out _, out _)) return null;
            return new ProcessIdentity(FinalPath(path), created);
        }
        finally { CloseHandle(handle); }
    }

    /// <summary>Resolves junctions the same way Python's Path.resolve() does, so recorded identities compare equal.</summary>
    public static string FinalPath(string path)
    {
        const uint FILE_READ_ATTRIBUTES = 0x80, SHARE_ALL = 7, OPEN_EXISTING = 3, FILE_FLAG_BACKUP_SEMANTICS = 0x02000000;
        var file = CreateFileW(path, FILE_READ_ATTRIBUTES, SHARE_ALL, IntPtr.Zero, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, IntPtr.Zero);
        if (file == new IntPtr(-1)) return path;
        try
        {
            var buffer = new StringBuilder(32768);
            uint length = GetFinalPathNameByHandleW(file, buffer, (uint)buffer.Capacity, 0);
            if (length == 0 || length >= buffer.Capacity) return path;
            var result = buffer.ToString();
            if (result.StartsWith(@"\\?\UNC\", StringComparison.Ordinal)) return @"\\" + result[8..];
            if (result.StartsWith(@"\\?\", StringComparison.Ordinal)) return result[4..];
            return result;
        }
        finally { CloseHandle(file); }
    }

    [DllImport("kernel32.dll", SetLastError = true)]
    static extern IntPtr CreateToolhelp32Snapshot(uint flags, uint pid);

    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    static extern bool Process32FirstW(IntPtr snapshot, ref PROCESSENTRY32W entry);

    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    static extern bool Process32NextW(IntPtr snapshot, ref PROCESSENTRY32W entry);

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    struct PROCESSENTRY32W
    {
        public uint dwSize, cntUsage, th32ProcessID;
        public IntPtr th32DefaultHeapID;
        public uint th32ModuleID, cntThreads, th32ParentProcessID;
        public int pcPriClassBase;
        public uint dwFlags;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 260)] public string szExeFile;
    }

    /// <summary>PID to parent PID. MySQL's recorded process is a monitor whose child owns the socket.</summary>
    public static Dictionary<int, int> ParentPids()
    {
        var result = new Dictionary<int, int>();
        var snap = CreateToolhelp32Snapshot(2, 0);
        if (snap == new IntPtr(-1)) return result;
        try
        {
            var e = new PROCESSENTRY32W { dwSize = (uint)Marshal.SizeOf<PROCESSENTRY32W>() };
            if (!Process32FirstW(snap, ref e)) return result;
            do result[(int)e.th32ProcessID] = (int)e.th32ParentProcessID;
            while (Process32NextW(snap, ref e));
        }
        finally { CloseHandle(snap); }
        return result;
    }

    /// <summary>Port to owning PID for IPv4 listeners, read from the system table without connecting.</summary>
    public static Dictionary<int, int> TcpListeners()
    {
        const int AF_INET = 2, TCP_TABLE_OWNER_PID_LISTENER = 3;
        var result = new Dictionary<int, int>();
        int size = 0;
        GetExtendedTcpTable(IntPtr.Zero, ref size, false, AF_INET, TCP_TABLE_OWNER_PID_LISTENER, 0);
        for (int attempt = 0; attempt < 4; attempt++)
        {
            var buffer = Marshal.AllocHGlobal(size);
            try
            {
                uint rc = GetExtendedTcpTable(buffer, ref size, false, AF_INET, TCP_TABLE_OWNER_PID_LISTENER, 0);
                if (rc == 122) continue;
                if (rc != 0) throw new InvalidOperationException("无法读取 TCP 监听表，错误码 " + rc);
                int count = Marshal.ReadInt32(buffer);
                for (int i = 0; i < count; i++)
                {
                    var row = buffer + 4 + i * 24;
                    uint rawPort = (uint)Marshal.ReadInt32(row, 8);
                    int port = (int)(((rawPort & 0xff) << 8) | ((rawPort >> 8) & 0xff));
                    int pid = Marshal.ReadInt32(row, 20);
                    result.TryAdd(port, pid);
                }
                return result;
            }
            finally { Marshal.FreeHGlobal(buffer); }
        }
        throw new InvalidOperationException("TCP 监听表一直在变化，稍后再试");
    }
}

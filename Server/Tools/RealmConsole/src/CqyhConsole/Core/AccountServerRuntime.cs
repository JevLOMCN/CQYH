using System.Diagnostics;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace CqyhConsole.Core;

/// <summary>
/// Detects whether WsAccountServer can launch without a missing Microsoft.NETCore.App framework.
/// Prefers self-contained packages so machines need not install .NET 8 separately.
/// </summary>
public static class AccountServerRuntime
{
    // Canonical account package is D:\AccountServer → net8 self-contained.
    // Download links stay on .NET 8 so UI text matches the shipped TFM.
    public const string DotNetRuntimeUrl =
        "https://aka.ms/dotnet-core-applaunch?framework=Microsoft.NETCore.App&framework_version=8.0.0&arch=x64&rid=win-x64&os=win10";

    public const string DotNetDownloadUrl = "https://dotnet.microsoft.com/download/dotnet/8.0";

    // Back-compat aliases for older call sites / prompts.
    public const string DotNet8RuntimeUrl = DotNetRuntimeUrl;
    public const string DotNet8DesktopUrl = DotNetDownloadUrl;

    public enum Kind
    {
        MissingExe,
        SelfContained,
        FrameworkDependent,
        BrokenHybrid,
        Unknown,
    }

    public sealed record Probe(
        Kind Kind,
        string AccountDir,
        string? FrameworkName,
        string? FrameworkVersion,
        bool HostfxrBesideExe,
        bool CoreClrBesideExe,
        bool SystemNetCoreApp8Present,
        bool Runnable);

    public static string AccountDir(string runtimeRoot) =>
        Path.Combine(ConsoleSettings.Normalize(runtimeRoot), "account");

    public static Probe Inspect(string runtimeRoot)
    {
        var account = AccountDir(runtimeRoot);
        var exe = Path.Combine(account, "WsAccountServer.exe");
        if (!File.Exists(exe))
        {
            return new Probe(Kind.MissingExe, account, null, null, false, false,
                HasSystemNetCoreApp8(), false);
        }

        var hostfxr = File.Exists(Path.Combine(account, "hostfxr.dll"));
        var coreclr = File.Exists(Path.Combine(account, "coreclr.dll"))
                      && File.Exists(Path.Combine(account, "System.Private.CoreLib.dll"));
        var system8 = HasSystemNetCoreApp8();
        var singleFile = IsSingleFileSelfContainedExe(exe);
        var cfgPath = Path.Combine(account, "WsAccountServer.runtimeconfig.json");
        var (kind, fwName, fwVer) = ClassifyRuntimeConfig(cfgPath);

        // PublishSingleFile: one large exe. Never override a BrokenHybrid (FDD + hostfxr) detection.
        if (singleFile && kind != Kind.BrokenHybrid)
            kind = Kind.SelfContained;

        bool runnable = kind switch
        {
            // Single-file SC next to hostfxr.dll still fails at launch ("No frameworks"); never treat as runnable.
            Kind.SelfContained => singleFile ? !hostfxr : (coreclr && !hostfxr),
            Kind.FrameworkDependent => !hostfxr && system8,
            Kind.BrokenHybrid => false,
            _ => singleFile && !hostfxr,
        };

        return new Probe(kind, account, fwName, fwVer, hostfxr, coreclr, system8, runnable);
    }

    public static bool IsSelfContainedPackage(string accountDir)
    {
        if (!Directory.Exists(accountDir)) return false;
        var exe = Path.Combine(accountDir, "WsAccountServer.exe");
        if (!File.Exists(exe)) return false;

        // Preferred: PublishSingleFile self-contained (no DLL carpet).
        if (IsSingleFileSelfContainedExe(exe)
            && !File.Exists(Path.Combine(accountDir, "hostfxr.dll")))
            return true;

        var (kind, _, _) = ClassifyRuntimeConfig(Path.Combine(accountDir, "WsAccountServer.runtimeconfig.json"));
        if (kind != Kind.SelfContained) return false;
        return File.Exists(Path.Combine(accountDir, "coreclr.dll"))
               || File.Exists(Path.Combine(accountDir, "hostfxr.dll"));
    }

    /// <summary>Heuristic for dotnet PublishSingleFile + SelfContained output.</summary>
    public static bool IsSingleFileSelfContainedExe(string exePath)
    {
        try
        {
            if (!File.Exists(exePath)) return false;
            // Compressed net8 win-x64 SC single-file is typically ~30MB+; stubs are tiny.
            return new FileInfo(exePath).Length >= 8L * 1024 * 1024;
        }
        catch { return false; }
    }

    /// <summary>Hard-block reason for启服 when the account process cannot start.</summary>
    public static string? MissingRuntimeBlockReason(string runtimeRoot)
    {
        var probe = Inspect(runtimeRoot);
        if (probe.Runnable) return null;

        return probe.Kind switch
        {
            Kind.MissingExe =>
                "运行目录缺少账号服：\n" + Path.Combine(probe.AccountDir, "WsAccountServer.exe") +
                "\n请指向完整发布包，或一键部署自带 .NET 运行时的账号服。",

            Kind.BrokenHybrid =>
                "账号服目录混入了 hostfxr.dll，但 WsAccountServer.runtimeconfig.json 仍是框架依赖模式" +
                "（需要 Microsoft.NETCore.App " + (probe.FrameworkVersion ?? "8.0") + "）。\n" +
                "本机即使已装对应 Runtime 也会被本地 hostfxr 劫持到：\n" + probe.AccountDir +
                "\n结果：No frameworks were found。\n" +
                "请一键部署「自包含」账号服（来源 D:\\AccountServer / net8），或删除目录内 hostfxr/hostpolicy 后使用系统 .NET 8。",

            Kind.FrameworkDependent =>
                "账号服是框架依赖发布，本机未检测到可用的 Microsoft.NETCore.App（需 ≥ " +
                (probe.FrameworkVersion ?? "8.0") + "）。\n" +
                "目录：\n" + probe.AccountDir +
                "\n推荐一键部署自包含账号服（D:\\AccountServer net8）；也可安装 .NET 8 Runtime（x64）后重试。",

            _ =>
                "账号服运行时配置异常，无法确认能否启动：\n" + probe.AccountDir +
                "\n请一键部署自包含账号服（D:\\AccountServer）。",
        };
    }

    public static string DeployPromptBody(string runtimeRoot)
    {
        var reason = MissingRuntimeBlockReason(runtimeRoot) ?? "账号服运行时需要修复。";
        return reason +
               "\n\n可一键把控制台内置 BundledAccountServer（单文件自包含 WsAccountServer）部署到本区 runtime\\account。" +
               "\n部署后无需再装系统 .NET，目录里主要是一个 exe + 回退标记。" +
               "\n\n现在部署？";
    }

    public static string InstallPromptBody(string runtimeRoot)
    {
        var reason = MissingRuntimeBlockReason(runtimeRoot) ?? "缺少 .NET Runtime。";
        return reason +
               "\n\n若暂时没有可用的自包含发布包，可打开微软下载页安装 .NET 8 Runtime（x64）。" +
               "\n控制台本身若是框架依赖版，还需对应的 Windows Desktop Runtime。" +
               "\n\n打开下载页？";
    }

    /// <summary>Expose framework classification for deploy messages (net8 vs net9 wording).</summary>
    public static (Kind Kind, string? Name, string? Version) DescribeFramework(string accountDir) =>
        ClassifyRuntimeConfig(Path.Combine(accountDir, "WsAccountServer.runtimeconfig.json"));

    public static bool TryOpenDotNetInstallPage()
    {
        try
        {
            Process.Start(new ProcessStartInfo(DotNetDownloadUrl) { UseShellExecute = true });
            return true;
        }
        catch
        {
            try
            {
                Process.Start(new ProcessStartInfo(DotNetRuntimeUrl) { UseShellExecute = true });
                return true;
            }
            catch { return false; }
        }
    }

    public static bool HasSystemNetCoreApp8() => HasSystemNetCoreApp(8) || HasSystemNetCoreApp(9) || HasSystemNetCoreApp(10);

    public static bool HasSystemNetCoreApp(int major)
    {
        try
        {
            var dotnet = ResolveDotnetExe();
            if (dotnet != null)
            {
                var psi = new ProcessStartInfo(dotnet, "--list-runtimes")
                {
                    RedirectStandardOutput = true,
                    RedirectStandardError = true,
                    UseShellExecute = false,
                    CreateNoWindow = true,
                };
                using var p = Process.Start(psi);
                if (p == null) return ProbeSharedFolders(major);
                var output = p.StandardOutput.ReadToEnd();
                p.WaitForExit(8000);
                if (Regex.IsMatch(output, @"Microsoft\.NETCore\.App\s+" + major + @"\.", RegexOptions.CultureInvariant))
                    return true;
            }
        }
        catch { }

        return ProbeSharedFolders(major);
    }

    static bool ProbeSharedFolders(int major)
    {
        var prefix = major + ".";
        foreach (var root in new[]
                 {
                     Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles), "dotnet"),
                     Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFilesX86), "dotnet"),
                 })
        {
            var shared = Path.Combine(root, "shared", "Microsoft.NETCore.App");
            if (!Directory.Exists(shared)) continue;
            foreach (var dir in Directory.EnumerateDirectories(shared))
            {
                var name = Path.GetFileName(dir);
                if (name != null && name.StartsWith(prefix, StringComparison.Ordinal))
                    return true;
            }
        }
        return false;
    }

    static string? ResolveDotnetExe()
    {
        var fromPath = FindOnPath("dotnet.exe");
        if (fromPath != null) return fromPath;
        foreach (var candidate in new[]
                 {
                     Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles), "dotnet", "dotnet.exe"),
                     Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFilesX86), "dotnet", "dotnet.exe"),
                 })
        {
            if (File.Exists(candidate)) return candidate;
        }
        return null;
    }

    static string? FindOnPath(string fileName)
    {
        var path = Environment.GetEnvironmentVariable("PATH") ?? "";
        foreach (var dir in path.Split(Path.PathSeparator, StringSplitOptions.RemoveEmptyEntries))
        {
            try
            {
                var full = Path.Combine(dir.Trim('"'), fileName);
                if (File.Exists(full)) return full;
            }
            catch { }
        }
        return null;
    }

    static (Kind Kind, string? Name, string? Version) ClassifyRuntimeConfig(string path)
    {
        if (!File.Exists(path)) return (Kind.Unknown, null, null);
        try
        {
            using var doc = JsonDocument.Parse(File.ReadAllText(path));
            if (!doc.RootElement.TryGetProperty("runtimeOptions", out var opts))
                return (Kind.Unknown, null, null);

            if (opts.TryGetProperty("includedFrameworks", out var included)
                && included.ValueKind == JsonValueKind.Array
                && included.GetArrayLength() > 0)
            {
                string? name = null, ver = null;
                foreach (var item in included.EnumerateArray())
                {
                    if (item.TryGetProperty("name", out var n)) name = n.GetString();
                    if (item.TryGetProperty("version", out var v)) ver = v.GetString();
                    break;
                }
                return (Kind.SelfContained, name, ver);
            }

            if (opts.TryGetProperty("framework", out var fw) && fw.ValueKind == JsonValueKind.Object)
            {
                var name = fw.TryGetProperty("name", out var n) ? n.GetString() : null;
                var ver = fw.TryGetProperty("version", out var v) ? v.GetString() : null;
                var dir = Path.GetDirectoryName(path) ?? "";
                var hostfxr = File.Exists(Path.Combine(dir, "hostfxr.dll"));
                // FDD runtimeconfig + local hostfxr (without shared/) is the exact failure users hit.
                if (hostfxr) return (Kind.BrokenHybrid, name, ver);
                return (Kind.FrameworkDependent, name, ver);
            }

            // No framework section and no includedFrameworks — treat as SC-like if natives exist.
            var account = Path.GetDirectoryName(path) ?? "";
            if (File.Exists(Path.Combine(account, "coreclr.dll")))
                return (Kind.SelfContained, null, null);
            return (Kind.Unknown, null, null);
        }
        catch
        {
            return (Kind.Unknown, null, null);
        }
    }
}

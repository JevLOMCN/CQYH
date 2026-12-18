using System.Diagnostics;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json.Nodes;

namespace CqyhConsole.Core;

/// <summary>
/// Detects / deploys WsAccountServer builds that fall back ClassAvailability binds to 0.0.0.0
/// when the advertised entry IP is an elastic/public address not present on a local NIC.
/// </summary>
public static class AccountServerFallback
{
    public const string MarkerFileName = ".class-availability-any-fallback";
    public const string ReadmeFileName = "CLASS_AVAILABILITY_ANY_FALLBACK.txt";
    public const string DeployPromptTitle = "需要更新账号服";
    public const string BundledFolderName = "BundledAccountServer";
    const long MinSingleFileBytes = 30L * 1024 * 1024;

    // Single-file SC package: only the exe is required; markers are written on deploy.
    static readonly string[] RequiredFiles =
    {
        "WsAccountServer.exe",
    };

    public static bool SupportsAnyFallback(string runtimeRoot)
    {
        try
        {
            var account = AccountDir(runtimeRoot);
            var exe = Path.Combine(account, "WsAccountServer.exe");
            if (!File.Exists(exe)) return false;
            if (File.Exists(Path.Combine(account, ReadmeFileName))) return true;
            return File.Exists(Path.Combine(account, MarkerFileName));
        }
        catch { return false; }
    }

    /// <summary>Self-contained + 0.0.0.0 fallback markers — ready to start without copying.</summary>
    public static bool IsQualifiedAccountPackage(string accountDir)
    {
        if (!AccountServerRuntime.IsSelfContainedPackage(accountDir)) return false;
        return File.Exists(Path.Combine(accountDir, MarkerFileName))
               || File.Exists(Path.Combine(accountDir, ReadmeFileName));
    }

    public static string? MissingFallbackBlockReason(string runtimeRoot, string publicIp)
    {
        var hint = EndpointConfig.BindabilityHint(publicIp);
        if (hint == null) return null;
        if (SupportsAnyFallback(runtimeRoot)) return null;
        return CompactBindHint(publicIp) +
               "\n七职业 ClassAvailability 会监听该 IP 的 WS+1。" +
               "\n当前区服账号服未见 0.0.0.0 回退能力，启服会被 ClassAvailability 直接打挂。";
    }

    public static string DeployPromptBody(string runtimeRoot, string publicIp)
    {
        var reason = MissingFallbackBlockReason(runtimeRoot, publicIp)
                     ?? CompactBindHint(publicIp);
        return reason +
               "\n\n可一键把带公网入口回退能力的账号服部署到本区 runtime\\account。" +
               "\n部署成功后即可用该公网入口 IP 启动（ClassAvailability 绑定回退 0.0.0.0）。" +
               "\n\n现在部署？";
    }

    /// <summary>Account package shipped beside the console EXE — the only deploy source.</summary>
    public static string? ResolveBundledAccountDir()
    {
        try
        {
            var bundled = Path.Combine(AppContext.BaseDirectory.TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar),
                BundledFolderName);
            if (QualifiedBundledSource(bundled))
                return ConsoleSettings.Normalize(bundled);
        }
        catch { }
        return null;
    }

    public static string? FindSourceAccountDir(ConsoleSettings settings) => ResolveBundledAccountDir();

    public static (bool Ok, string Message) DeployToRuntime(ConsoleSettings settings)
    {
        var runtimeRoot = ConsoleSettings.Normalize(settings.RuntimeRoot);
        if (!Directory.Exists(runtimeRoot))
            return (false, "运行目录不存在：" + runtimeRoot);

        var dest = AccountDir(runtimeRoot);
        var source = ResolveBundledAccountDir();
        if (source == null)
        {
            var bundledPath = Path.Combine(AppContext.BaseDirectory, BundledFolderName);
            return (false,
                "控制台内置账号服缺失或不合格（需要 BundledAccountServer\\WsAccountServer.exe ≥30MB）。\n" +
                "请使用带完整 BundledAccountServer 目录的「开区管理控制台」发布包，或手动拷贝服务器覆盖包 account 三文件。\n" +
                "期望路径：\n" + bundledPath +
                "\n\n不再从 D:\\AccountServer、release\\account 或 CQYH2\\account 读取，避免服务器上拷到半套残缺包。");
        }

        if (TrySkipRedeploy(dest, source, out var skipMessage))
        {
            try
            {
                WriteMarkers(dest);
                FixAccountExePath(runtimeRoot);
            }
            catch (Exception ex)
            {
                return (false, "账号服已合格，但写入回退标记失败：" + ex.Message + "\n" + dest);
            }

            return (true, skipMessage);
        }

        try
        {
            Directory.CreateDirectory(dest);
            ClearAccountBinaries(dest);

            foreach (var name in RequiredFiles)
            {
                var from = Path.Combine(source, name);
                if (!File.Exists(from))
                    return (false, "内置账号服缺少 " + name + "：" + source);
                File.Copy(from, Path.Combine(dest, name), overwrite: true);
            }

            foreach (var marker in new[] { MarkerFileName, ReadmeFileName })
            {
                var from = Path.Combine(source, marker);
                if (File.Exists(from))
                    File.Copy(from, Path.Combine(dest, marker), overwrite: true);
            }

            WriteMarkers(dest);
            MaybeRefreshWsRuntime(settings, runtimeRoot);
            FixAccountExePath(runtimeRoot);

            var verify = VerifyDeployedAccount(dest, runSelfTest: true);
            if (!verify.Ok)
                return (false, "内置账号服已复制，但自检未通过：\n" + verify.Detail + "\n目标：" + dest);

            return (true,
                "已从内建 BundledAccountServer 部署账号服到：\n" + dest +
                "\n来源（随控制台 EXE）：\n" + source +
                DescribePackage(dest) +
                "\n自检：" + verify.Detail);
        }
        catch (Exception ex)
        {
            return (false, "部署账号服失败：" + ex.Message);
        }
    }

    static bool TrySkipRedeploy(string dest, string source, out string message)
    {
        message = "";
        if (!Directory.Exists(dest)) return false;
        var destExe = Path.Combine(dest, "WsAccountServer.exe");
        var srcExe = Path.Combine(source, "WsAccountServer.exe");
        if (!File.Exists(destExe) || !File.Exists(srcExe)) return false;
        if (!Sha256Equals(destExe, srcExe)) return false;

        var verify = VerifyDeployedAccount(dest, runSelfTest: true);
        if (!verify.Ok) return false;

        message =
            "本区账号服已与控制台内置包一致（SHA256 相同），自检通过，无需再拷贝：\n" + dest +
            "\n" + verify.Detail + DescribePackage(dest);
        return true;
    }

    public static (bool Ok, string Detail) VerifyDeployedAccount(string accountDir, bool runSelfTest)
    {
        var exe = Path.Combine(accountDir, "WsAccountServer.exe");
        if (!File.Exists(exe))
            return (false, "缺少 WsAccountServer.exe");

        var length = new FileInfo(exe).Length;
        if (length < MinSingleFileBytes)
            return (false, "WsAccountServer.exe 过小（" + length + " 字节），不是合格的单文件自包含包（需 ≥30MB）。");

        foreach (var forbidden in new[]
                 {
                     "hostfxr.dll", "hostpolicy.dll", "coreclr.dll",
                     "WsAccountServer.deps.json", "WsAccountServer.runtimeconfig.json",
                 })
        {
            if (File.Exists(Path.Combine(accountDir, forbidden)))
                return (false, "目录中仍残留 " + forbidden + " —— 会继续触发 No frameworks，请先清空 account 再部署。");
        }

        if (!AccountServerRuntime.IsSelfContainedPackage(accountDir))
            return (false, "仍被判定为非自包含包（常见原因：旁路 hostfxr 或残缺 runtimeconfig）。");

        if (!HasFallbackMarkers(accountDir))
            return (false, "缺少 0.0.0.0 ClassAvailability 回退标记。");

        var runtimeRoot = Path.GetDirectoryName(accountDir.TrimEnd(Path.DirectorySeparatorChar)) ?? accountDir;
        if (!AccountServerRuntime.Inspect(runtimeRoot).Runnable)
            return (false, "账号服运行时探测仍不可启动（请检查 hostfxr 残留或框架依赖配置）。");

        if (!runSelfTest)
            return (true, "结构检查通过（未运行 --self-test）。");

        var (selfOk, selfDetail) = RunAccountSelfTest(exe);
        return selfOk
            ? (true, "无 hostfxr、exe≥30MB、--self-test 通过。" + selfDetail)
            : (false, "WsAccountServer.exe --self-test 失败：" + selfDetail);
    }

    static (bool Ok, string Detail) RunAccountSelfTest(string exePath)
    {
        try
        {
            var psi = new ProcessStartInfo(exePath, "--self-test")
            {
                RedirectStandardOutput = true,
                RedirectStandardError = true,
                UseShellExecute = false,
                CreateNoWindow = true,
            };
            using var process = Process.Start(psi);
            if (process == null) return (false, "无法启动进程");
            if (!process.WaitForExit(120_000))
            {
                try { process.Kill(entireProcessTree: true); } catch { }
                return (false, "超时（120s）");
            }

            var err = process.StandardError.ReadToEnd();
            var tail = process.ExitCode == 0
                ? ""
                : (string.IsNullOrWhiteSpace(err) ? "" : "\n" + err.Trim());
            return process.ExitCode == 0
                ? (true, tail)
                : (false, "退出码 " + process.ExitCode + tail);
        }
        catch (Exception ex)
        {
            return (false, ex.Message);
        }
    }

    static bool Sha256Equals(string pathA, string pathB)
    {
        try
        {
            using var sha = SHA256.Create();
            var a = sha.ComputeHash(File.ReadAllBytes(pathA));
            sha.Initialize();
            var b = sha.ComputeHash(File.ReadAllBytes(pathB));
            return a.AsSpan().SequenceEqual(b);
        }
        catch { return false; }
    }

    static bool HasFallbackMarkers(string accountDir)
    {
        try
        {
            if (File.Exists(Path.Combine(accountDir, ReadmeFileName))) return true;
            return File.Exists(Path.Combine(accountDir, MarkerFileName));
        }
        catch { return false; }
    }

    static bool QualifiedBundledSource(string bundledDir)
    {
        var exe = Path.Combine(bundledDir, "WsAccountServer.exe");
        return File.Exists(exe) && new FileInfo(exe).Length >= MinSingleFileBytes;
    }

    public static string CompactBindHint(string host)
    {
        host = (host ?? "").Trim();
        if (host.Length == 0) return "入口 IP 不能为空。";
        return "入口 IP " + host + " 当前不能在本机绑定（弹性公网/NAT）。";
    }

    static string DescribePackage(string accountDir)
    {
        try
        {
            var (kind, name, ver) = AccountServerRuntime.DescribeFramework(accountDir);
            if (kind == AccountServerRuntime.Kind.SelfContained)
            {
                var exe = Path.Combine(accountDir, "WsAccountServer.exe");
                var single = AccountServerRuntime.IsSingleFileSelfContainedExe(exe);
                var tfm = ver != null && ver.StartsWith("8.", StringComparison.Ordinal) ? "net8" :
                    ver != null && ver.StartsWith("9.", StringComparison.Ordinal) ? "net9" : "自包含";
                return "\n运行时：" + (single ? "单文件自包含" : "自包含") + " win-x64（" + tfm +
                       (string.IsNullOrWhiteSpace(ver) ? "" : " / " + (name ?? "Microsoft.NETCore.App") + " " + ver) +
                       "）";
            }
            if (kind == AccountServerRuntime.Kind.FrameworkDependent)
                return "\n运行时：框架依赖（" + (name ?? "Microsoft.NETCore.App") + " " + (ver ?? "?") + "）";
        }
        catch { }
        return "\n运行时：自包含（无需系统安装 .NET Runtime）";
    }

    static string AccountDir(string runtimeRoot) =>
        Path.Combine(ConsoleSettings.Normalize(runtimeRoot), "account");

    static void ClearAccountBinaries(string accountDir)
    {
        if (!Directory.Exists(accountDir)) return;
        foreach (var file in Directory.EnumerateFiles(accountDir))
        {
            var name = Path.GetFileName(file);
            // Keep local appsettings / user overrides; replace everything else.
            if (name.Equals("appsettings.json", StringComparison.OrdinalIgnoreCase)) continue;
            if (name.EndsWith(".bak", StringComparison.OrdinalIgnoreCase)) continue;
            try { File.Delete(file); } catch { }
        }
    }

    static void WriteMarkers(string accountDir)
    {
        Directory.CreateDirectory(accountDir);
        File.WriteAllText(Path.Combine(accountDir, MarkerFileName), "1\n", new UTF8Encoding(false));
        File.WriteAllText(
            Path.Combine(accountDir, ReadmeFileName),
            "WsAccountServer ClassAvailability binds 0.0.0.0 when the advertised WS entry IP is not locally assignable.\nSource: D:\\AccountServer (net8 self-contained).\n",
            new UTF8Encoding(false));
    }

    static void MaybeRefreshWsRuntime(ConsoleSettings settings, string runtimeRoot)
    {
        if (string.IsNullOrWhiteSpace(settings.ReleaseRoot)) return;
        var src = Path.Combine(ConsoleSettings.Normalize(settings.ReleaseRoot), "runtime", "ws_runtime.py");
        var dst = Path.Combine(runtimeRoot, "ws_runtime.py");
        if (!File.Exists(src) || !File.Exists(dst)) return;
        try
        {
            var srcText = File.ReadAllText(src);
            var dstText = File.ReadAllText(dst);
            if (!string.Equals(srcText, dstText, StringComparison.Ordinal))
                File.Copy(src, dst, overwrite: true);
        }
        catch { }
    }

    static void FixAccountExePath(string runtimeRoot)
    {
        var layoutPath = Path.Combine(runtimeRoot, "runtime-layout.json");
        if (!File.Exists(layoutPath)) return;
        try
        {
            var node = JsonNode.Parse(File.ReadAllText(layoutPath)) as JsonObject;
            if (node == null) return;
            var localExe = Path.Combine(runtimeRoot, "account", "WsAccountServer.exe").Replace('\\', '/');
            node["account_exe"] = localExe;
            var accountConfig = Path.Combine(runtimeRoot, "private", "appsettings.json");
            if (File.Exists(accountConfig))
                node["account_config"] = accountConfig.Replace('\\', '/');
            File.WriteAllText(
                layoutPath,
                node.ToJsonString(new System.Text.Json.JsonSerializerOptions { WriteIndented = true }) + Environment.NewLine,
                new UTF8Encoding(false));
        }
        catch { }
    }
}

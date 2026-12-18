using System.Diagnostics;

namespace Wushuang.Launcher.Core;

public sealed class GameLauncher(Action<string> log, GameInstanceLimit? instanceLimit = null)
{
    private readonly GameInstanceLimit _limit = instanceLimit ?? GameInstanceLimit.Default;

    public static void ValidateClient(string root)
    {
        var rel = LauncherSettings.RequireGameRelativePath(root);
        var exe = Path.Combine(root, rel);
        using var fs = File.OpenRead(exe);
        using var br = new BinaryReader(fs);
        if (br.ReadUInt16() != 0x5A4D || fs.Length < 64)
            throw new InvalidDataException("游戏程序不是有效的 PE 文件。");
        fs.Position = 60;
        var pe = br.ReadUInt32();
        if (pe > fs.Length - 6)
            throw new InvalidDataException("游戏程序 PE 头无效。");
        fs.Position = pe;
        if (br.ReadUInt32() != 0x4550)
            throw new InvalidDataException("游戏程序不是有效的 PE 文件。");
        var machine = br.ReadUInt16();
        // IMAGE_FILE_MACHINE_I386=0x14C, AMD64=0x8664
        if (machine is not (0x014C or 0x8664))
            throw new InvalidDataException("游戏程序架构不受支持（需要 x86 或 x64）。");
    }

    public static string ResolveMode(LauncherSettings settings)
    {
        if (settings.LaunchMode != "Auto")
            return settings.LaunchMode;

        if (SwvenClientCrypto.IsSwvenClient(settings.ClientRoot)
            && SwvenHookProfile.TryLoad(settings.ClientRoot, out _))
            return "SwvenHook";

        if (LauncherSettings.IsSourceReleaseClient(settings.ClientRoot))
            return "Sdot";

        // 当前真端 Shipping（Win32）走 -sdot；配套 Win64 仍按版本号区分 Sdo/WeGame
        if (LauncherSettings.IsWin32Client(settings.ClientRoot))
            return "Sdot";

        var rel = LauncherSettings.RequireGameRelativePath(settings.ClientRoot);
        var info = FileVersionInfo.GetVersionInfo(Path.Combine(settings.ClientRoot, rel));
        return info.ProductBuildPart is > 0 and < 40000 ? "Sdo" : "WeGame";
    }

    public static IReadOnlyList<string> BuildArguments(
        string mode,
        GameServer server,
        string account,
        string ticket,
        string invitationCode,
        string uuid,
        string password = "")
    {
        var host = SanitizeArg(server.Endpoint.Host, "服务器地址", forbidQuote: true);
        var display = SanitizeArg(server.DisplayName, "区服显示名", forbidQuote: true);
        // 库存客户端需在游戏内输账号密码时，账号/密码可为空，只固定 -ip 区服
        account = SanitizeArg(account ?? "", "账号", allowEmpty: true, forbidQuote: true);
        password = SanitizeArg(password ?? "", "密码", allowEmpty: true, forbidQuote: true);
        ticket = SanitizeArg(ticket ?? "", "游戏票据", allowEmpty: true);
        invitationCode = SanitizeArg(invitationCode ?? "", "邀请码", allowEmpty: true);
        uuid = SanitizeArg(uuid ?? "", "PromotionUuid", allowEmpty: true);

        if (host.Contains(',') || display.Contains(','))
            throw new ArgumentException("服务器地址或显示名称不能包含逗号。");

        var port = server.Endpoint.Port;
        var ipArg = $"-ip={server.AreaId},{server.ServerGroup},{host},{port},{host},{port},{display}";

        if (mode == "Sdot")
        {
            // 真端：-sdot -ip=区服（不带 -log，避免弹出 CMD 日志窗）
            var args = new List<string> { "-sdot", ipArg };
            if (account.Length > 0)
                args.Add("-userName=" + account);
            if (password.Length > 0)
                args.Add("-password=" + password);
            if (ticket.Length > 0)
                args.Add("-ticket=" + ticket);
            if (invitationCode.Length > 0)
                args.Add("-inviteCode=" + invitationCode);
            if (uuid.Length > 0)
                args.Add("-promotionUUID=" + uuid);
            return args;
        }

        if (mode == "Sdo")
        {
            var args = new List<string> { "-sdo", ipArg };
            if (account.Length > 0)
                args.Add("-userName=" + account);
            if (password.Length > 0)
                args.Add("-password=" + password);
            if (ticket.Length > 0)
                args.Add("-ticket=" + ticket);
            if (invitationCode.Length > 0)
                args.Add("-inviteCode=" + invitationCode);
            if (uuid.Length > 0)
                args.Add("-promotionUUID=" + uuid);
            return args;
        }

        if (mode == "WeGame")
        {
            return
            [
                $"-wegame={server.AreaId},{server.ServerGroup},{host},{port},{server.AreaId},{server.ServerGroup},{host},{port},{display}",
                $"/ip:{server.AreaId},{server.ServerGroup}," + host,
                $"/port:{port}",
                "/ticket:" + ticket,
                "/AreaName:" + display
            ];
        }

        if (mode == "SwvenHook")
            throw new InvalidOperationException("SwvenHook 模式请使用 BuildSwvenHookCommandLine。");

        throw new ArgumentException("未知启动模式。");
    }

    public static string BuildSwvenHookCommandLine(string clientRoot, GameServer server, string gameTicket)
    {
        if (!SwvenHookProfile.TryLoad(clientRoot, out var profile))
            throw new InvalidDataException("未找到有效的 launcher.ini（含 inject_dll 与双 -start=）。");
        var ticket = SanitizeArg(gameTicket ?? "", "游戏票据", allowEmpty: true);
        return profile.BuildCommandLine(server, ticket);
    }

    private static string SanitizeArg(string value, string field, bool allowEmpty = false, bool forbidQuote = false)
    {
        value ??= "";

        var cleaned = value.Replace("\0", "", StringComparison.Ordinal)
            .Replace("\r", "", StringComparison.Ordinal)
            .Replace("\n", "", StringComparison.Ordinal)
            .Trim();
        if (!allowEmpty && cleaned.Length == 0)
            throw new ArgumentException($"{field}为空，无法启动游戏。");
        if (forbidQuote && cleaned.Contains('"'))
            throw new ArgumentException($"{field}含非法字符。");
        if (cleaned.Any(static c => char.IsControl(c) && c is not '\t'))
            throw new ArgumentException($"{field}含非法控制字符。");
        return cleaned;
    }

    public async Task<Process> StartAsync(
        LauncherSettings settings,
        GameServer server,
        string account,
        string ticket,
        CancellationToken ct,
        string invitationCode = "",
        string launchKey = "",
        string password = "")
    {
        settings.Validate();
        ValidateClient(settings.ClientRoot);
        var mode = ResolveMode(settings);

        ct.ThrowIfCancellationRequested();
        if (GameProfileInitializer.IsPairedClient(settings.ClientRoot))
        {
            GameProfileInitializer.EnsureForClient(
                settings.ClientRoot,
                settings.DocumentsGameFolder,
                _limit.CountRunning() > 0,
                log);
        }
        else
        {
            log("检测到通用客户端，跳过配套配置注入。");
        }

        ct.ThrowIfCancellationRequested();

        Process process;
        if (mode == "SwvenHook")
        {
            if (SwvenHookLiftHost.IsLiftWorkerProcess)
            {
                process = StartSwvenHook(settings.ClientRoot, server, ticket, log);
            }
            else if (ProcessElevation.IsAdministrator())
            {
                log("当前已管理员权限，直接注入启动游戏（不打开客户端 Launcher.exe）。");
                process = StartSwvenHook(settings.ClientRoot, server, ticket, log);
            }
            else
            {
                process = await StartSwvenHookElevatedAsync(settings, server, ticket, log).ConfigureAwait(false)
                    ?? throw new IOException(
                        "未能在提权后检测到游戏进程。请以管理员运行复古传永并允许 UAC，或开启 AllowSwvenCefFallback 后使用客户端启动器兜底。");
            }
        }
        else
        {
            var rel = LauncherSettings.RequireGameRelativePath(settings.ClientRoot);
            var exe = Path.GetFullPath(Path.Combine(settings.ClientRoot, rel));
            var args = BuildArguments(mode, server, account, ticket, invitationCode, settings.PromotionUuid, password);

            using var auth = LauncherAuthorization.Create(launchKey);
            var psi = new ProcessStartInfo(exe)
            {
                WorkingDirectory = Path.GetDirectoryName(exe)!,
                UseShellExecute = false
            };
            foreach (var arg in args)
                psi.ArgumentList.Add(arg);
            psi.Environment[LauncherAuthorization.EnvironmentName] = auth.Token;
            process = _limit.Start(psi);
        }

        var arch = LauncherSettings.IsWin32Client(settings.ClientRoot) ? "32" : "64";
        log($"已启动 {arch} 位游戏，PID={process.Id}，模式={mode}，区服={server.DisplayName}({server.Endpoint})。");
        try
        {
            await Task.Delay(1000, CancellationToken.None).ConfigureAwait(false);
            if (process.HasExited)
                throw new IOException($"游戏进程提前退出，退出码 {process.ExitCode}。请检查客户端自身运行环境。");
            log("游戏进程已运行，区服已固定为登录器所选区服。");
            return process;
        }
        catch
        {
            process.Dispose();
            throw;
        }
    }

    private async Task<Process?> StartSwvenHookElevatedAsync(
        LauncherSettings settings,
        GameServer server,
        string ticket,
        Action<string> log)
    {
        Process? liftProc = null;
        try
        {
            var lift = SwvenHookLiftHost.EnsureLiftLauncher(AppContext.BaseDirectory, log);
            liftProc = SwvenHookLiftHost.StartLiftedGame(
                lift,
                settings.ClientRoot,
                server,
                settings.DocumentsGameFolder,
                ticket,
                log);

            for (var i = 0; i < 30; i++)
            {
                await Task.Delay(1000, CancellationToken.None).ConfigureAwait(false);
                if (TryFindRunningGameProcess(log, "SwvenHookLift") is { } found)
                    return found;
                if (liftProc.HasExited)
                    break;
            }

            if (liftProc.HasExited && liftProc.ExitCode != 0)
                log($"SwvenHookLift 退出码 {liftProc.ExitCode}。");
            else
                log("SwvenHook 在 30 秒内未检测到游戏进程（若取消了 UAC，请右键以管理员重新运行复古传永）。");
        }
        catch (Exception ex)
        {
            log("SwvenHook 提权启动失败：" + ex.Message);
        }
        finally
        {
            liftProc?.Dispose();
        }

        if (!settings.AllowSwvenCefFallback)
            return null;

        log("已启用 AllowSwvenCefFallback，回退到客户端 Launcher.exe …");
        SwvenLauncherIniWriter.SyncServer(settings.ClientRoot, server, ticket, log);
        var cef = SwvenLauncherIniWriter.StartCefLauncher(settings.ClientRoot, log);
        await Task.Delay(3000, CancellationToken.None).ConfigureAwait(false);
        return TryFindRunningGameProcess(log, "客户端 Launcher") ?? cef;
    }

    private static Process? TryFindRunningGameProcess(Action<string> log, string via)
    {
        foreach (var name in new[] { "MMOGame-Win64-Shipping", "MMOGame-Win32-Shipping", "MMOGame" })
        {
            foreach (var p in Process.GetProcessesByName(name))
            {
                try
                {
                    log($"游戏进程 PID={p.Id}（{via} 拉起）。");
                    return p;
                }
                catch
                {
                    p.Dispose();
                }
            }
        }

        return null;
    }

    internal Process StartSwvenHook(string clientRoot, GameServer server, string gameTicket, Action<string> log)
    {
        if (!SwvenHookProfile.TryLoad(clientRoot, out var profile))
            throw new InvalidDataException("launcher.ini 无效。");

        var clientRootFull = Path.GetFullPath(clientRoot);
        var exe = Path.GetFullPath(Path.Combine(clientRootFull, profile.GameRelativePath));
        if (!File.Exists(exe))
            throw new FileNotFoundException("游戏程序不存在。", exe);

        var hookDll = Path.GetFullPath(Path.Combine(clientRootFull, profile.InjectDllRelative));
        var cmdArgs = profile.BuildCommandLine(server, SanitizeArg(gameTicket ?? "", "游戏票据", allowEmpty: true));
        var env = profile.BuildInjectEnvironment(server, gameTicket ?? "");
        var startCount = System.Text.RegularExpressions.Regex.Matches(cmdArgs, @"-start=[A-Za-z0-9+/=]+").Count;
        var injectDlls = SwvenInjectDlls.Resolve(clientRootFull, profile);
        SwvenInjectDlls.ApplySdkTraceEnvironment(env, injectDlls);
        log(
            $"SwvenHook：注入 {string.Join(", ", injectDlls.Select(Path.GetFileName))}，" +
            $"AFD 目标 IP={env.GetValueOrDefault("MSHOOK_AFD_TARGET")}（preserve_port，不改原端口），" +
            $"区服命令行 {server.Endpoint.Host}:{server.Endpoint.Port}，票据端口 {server.TicketPort}，-start×{startCount}。");
        log("说明：对齐 CEF 进门时命令行不含 -sdo；CQYHHook 不钩 WinInet。可选 sdktrace64 仅用于拦外网 HTTP 对照。");
        log("启动参数（节选）：" + TrimForLog(cmdArgs, 220));

        _limit.EnsureCanStart();
        var proc = NativeDllInjector.StartWithDllInjection(
            exe,
            cmdArgs,
            clientRootFull,
            injectDlls,
            env);

        Thread.Sleep(300);
        if (HookModuleVerifier.TryFindModule(proc.Id, "CQYHHook.dll", out var hookPath))
            log("CQYHHook 已加载：" + hookPath);
        else
            log("警告：游戏进程内未检测到 CQYHHook.dll，请检查注入权限与 DLL 路径。");

        if (injectDlls.Any(p => Path.GetFileName(p).Equals("sdktrace64.dll", StringComparison.OrdinalIgnoreCase)))
        {
            if (HookModuleVerifier.TryFindModule(proc.Id, "sdktrace64.dll", out var tracePath))
                log("sdktrace64 已加载：" + tracePath);
            else
                log("警告：sdktrace64 注入失败；SDO/WinInet penalty 可能仍走外网 HTTP。");
        }
        else
            log("未注入 sdktrace64.dll（本机无该文件）；若仍出现 SDO :80，可对照 CEF 第三方抓包，非进门必要条件。");

        if (!env.ContainsKey("MSHOOK_AFD_TARGET") || string.IsNullOrWhiteSpace(env["MSHOOK_AFD_TARGET"]))
            log("警告：未设置 MSHOOK_AFD_TARGET，CQYHHook 将不会重定向 TCP。");

        return proc;
    }

    private static string TrimForLog(string text, int max)
    {
        if (text.Length <= max)
            return text;
        return text[..max] + "…";
    }

    private static string QuoteWindowsPath(string path)
    {
        if (!path.Contains(' ') || (path.StartsWith('"') && path.EndsWith('"')))
            return path.Contains(' ') ? $"\"{path}\"" : path;
        return $"\"{path}\"";
    }
}

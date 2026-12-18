using System.Text;
using System.Text.RegularExpressions;
using CqyhConsole.Core;

namespace CqyhConsole.Tests;

public sealed class CoreTests : IDisposable
{
    static readonly string Python = Environment.ExpandEnvironmentVariables(
        @"%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe");

    readonly string root = Path.Combine(Path.GetTempPath(), "cqyh-console-test-" + Guid.NewGuid().ToString("N"));

    public CoreTests()
    {
        Encoding.RegisterProvider(CodePagesEncodingProvider.Instance);
        Directory.CreateDirectory(root);
    }

    public void Dispose()
    {
        try { Directory.Delete(root, true); } catch (IOException) { }
    }

    static void WriteRunnableAccountStub(string runtimeRoot)
    {
        var account = Path.Combine(runtimeRoot, "account");
        Directory.CreateDirectory(account);
        // Stub a "single-file" sized exe so IsSelfContainedPackage recognizes SC without DLL carpet.
        var exe = Path.Combine(account, "WsAccountServer.exe");
        var stub = new byte[9 * 1024 * 1024];
        File.WriteAllBytes(exe, stub);
        File.WriteAllText(Path.Combine(account, AccountServerFallback.MarkerFileName), "1\n", new UTF8Encoding(false));
    }

    [Fact]
    public async Task Runner_streams_mixed_encodings_and_reports_exit_code()
    {
        Assert.True(File.Exists(Python), "Python not found: " + Python);
        File.WriteAllText(Path.Combine(root, "ws_runtime.py"),
            "import sys, time\n" +
            "print('动作 ' + sys.argv[1], flush=True)\n" +
            "sys.stdout.buffer.write('PowerShell 输出 GBK\\r\\n'.encode('gbk')); sys.stdout.buffer.flush()\n" +
            "time.sleep(0.3)\n" +
            "print('坏了', file=sys.stderr, flush=True)\n" +
            "sys.exit(3)\n", new UTF8Encoding(false));
        WriteRunnableAccountStub(root);
        var runner = new LifecycleRunner(new ConsoleSettings { RuntimeRoot = root, Python = Python });
        var lines = new List<string>();
        runner.Line += l => { lock (lines) lines.Add(l); };

        Assert.Null(runner.CheckReady());
        var first = runner.RunAsync(LifecycleAction.Start);
        Assert.True(runner.Busy);
        await Assert.ThrowsAsync<InvalidOperationException>(() => runner.RunAsync(LifecycleAction.Stop));
        int code = await first;

        Assert.Equal(3, code);
        Assert.False(runner.Busy);
        Assert.Contains("动作 start", lines);
        Assert.Contains("PowerShell 输出 GBK", lines);
        Assert.Contains("错误：坏了", lines);
        Assert.Contains(lines, l => l.Contains("失败，退出码 3"));
    }

    [Fact]
    public async Task Runner_releases_busy_after_launcher_exits_with_inherited_child_streams()
    {
        var pidFile = Path.Combine(root, "owned-child.pid");
        File.WriteAllText(Path.Combine(root, "ws_runtime.py"),
            "import subprocess,sys,pathlib\n" +
            "p=subprocess.Popen([sys.executable,'-c','import time;time.sleep(15)'])\n" +
            "pathlib.Path(__file__).with_name('owned-child.pid').write_text(str(p.pid))\n" +
            "print('READY fixture',flush=True)\n");
        WriteRunnableAccountStub(root);
        var runner = new LifecycleRunner(new ConsoleSettings { RuntimeRoot = root, Python = Python });
        try
        {
            var result = await runner.RunAsync(LifecycleAction.Start).WaitAsync(TimeSpan.FromSeconds(8));
            Assert.Equal(0, result);
            Assert.False(runner.Busy);
            Assert.Contains(runner.LastLines, line => line.Contains("启动器已退出"));
        }
        finally
        {
            if (File.Exists(pidFile))
            {
                using var child = System.Diagnostics.Process.GetProcessById(int.Parse(File.ReadAllText(pidFile)));
                if (!child.HasExited) { child.Kill(); child.WaitForExit(3000); }
            }
        }
    }

    [Fact]
    public void Runner_refuses_missing_script()
    {
        var runner = new LifecycleRunner(new ConsoleSettings { RuntimeRoot = root, Python = Python });
        Assert.Contains("ws_runtime.py", runner.CheckReady());
    }

    [Fact]
    public void Decode_prefers_utf8_and_falls_back_to_gbk()
    {
        var utf8 = Encoding.UTF8.GetBytes("服务端 ready");
        var gbk = Encoding.GetEncoding(936).GetBytes("服务端 ready");
        Assert.Equal("服务端 ready", LogFiles.Decode(utf8, 0, utf8.Length));
        Assert.Equal("服务端 ready", LogFiles.Decode(gbk, 0, gbk.Length));
    }

    [Fact]
    public void Lua_reader_skips_comments_and_reads_strings()
    {
        var lua = Path.Combine(root, "x.lua");
        File.WriteAllText(lua, "-- dwPort = 1\n\tdwPort = 8201,\n  szAreaName = '电信一区',\n");
        Assert.Equal(8201, PortConfig.ReadLuaInt(lua, "dwPort"));
        Assert.Equal("电信一区", PortConfig.ReadLuaString(lua, "szAreaName"));
        Assert.Null(PortConfig.ReadLuaInt(lua, "dwMissing"));
    }

    [Fact]
    public void Ready_marker_requires_log_written_after_start()
    {
        var log = Path.Combine(root, "game_server_1_x.log");
        File.WriteAllText(log, "line\n[I] all servers are ready\n");
        double now = DateTimeOffset.UtcNow.ToUnixTimeSeconds();
        Assert.True(LogFiles.ContainsSince(log, "all servers are ready", now - 60));
        Assert.False(LogFiles.ContainsSince(log, "all servers are ready", now + 60));
        Assert.False(LogFiles.ContainsSince(log, "not there", now - 60));
    }

    [Fact]
    public void Ready_survives_large_logs_rotation_and_resets_for_new_process()
    {
        var startup = Path.Combine(root, "startup.log");
        // Split the marker over a read-buffer boundary, followed by more than the old 512KB tail.
        File.WriteAllText(startup, new string('x', 65530) + "all servers are ready\n" + new string('x', 600000));
        var today = Path.Combine(root, "today.log");
        File.WriteAllText(today, "normal running log\n");
        var tracker = new GameReadyTracker();
        Assert.True(tracker.Check("pid:created-1", new[] { today, startup }, 0));
        File.Delete(startup);
        Assert.True(tracker.Check("pid:created-1", new[] { today }, 0));
        Assert.False(tracker.Check("pid:created-2", new[] { today }, 0));
        // Reopening the console can recover READY from an earlier day's retained startup log.
        File.WriteAllText(startup, "all servers are ready\n");
        Assert.True(new GameReadyTracker().Check("pid:created-2", new[] { today, startup }, 0));
    }

    [Fact]
    public void Tail_reads_file_held_open_for_writing()
    {
        var log = Path.Combine(root, "busy.log");
        using var writer = new FileStream(log, FileMode.Create, FileAccess.Write, FileShare.ReadWrite);
        var bytes = Encoding.UTF8.GetBytes("first\nsecond line\n");
        writer.Write(bytes);
        writer.Flush();
        Assert.Equal("second line", LogFiles.LastLine(log));
    }

    [Fact]
    public void Identity_of_current_process_resolves()
    {
        var id = Native.Identity(Environment.ProcessId);
        Assert.NotNull(id);
        Assert.True(File.Exists(id!.Value.Path));
        Assert.Null(Native.Identity(0));
    }

    [Fact]
    public void Service_binaries_prefer_release_exe_when_present()
    {
        var gs = Path.Combine(root, "bin", "gameserver");
        Directory.CreateDirectory(gs);
        File.WriteAllBytes(Path.Combine(gs, "gameserver64.exe"), new byte[] { 1 });
        File.WriteAllBytes(Path.Combine(gs, "gameserver64_d.exe"), new byte[] { 2 });
        var settings = new ConsoleSettings { RuntimeRoot = root };
        var exe = ServiceBinaries.ResolveExe(settings, "gameserver");
        Assert.EndsWith("gameserver64.exe", exe!, StringComparison.OrdinalIgnoreCase);
        Assert.True(ServiceBinaries.IsReleaseNamed(settings));
    }

    [Fact]
    public void Release_layout_validator_accepts_v2_package()
    {
        var release = @"D:\1.05\releases\ws-release-20261201-v2";
        Assert.True(Directory.Exists(release), "missing release package for local verification");
        var result = ReleaseLayout.ValidateReleaseRoot(release);
        Assert.True(result.Ok, string.Join(" | ", result.Items.Where(i => !i.Ok).Select(i => i.Path + ":" + i.Detail)));
        Assert.Contains(result.Items, i => i.Detail.Contains("gameserver", StringComparison.OrdinalIgnoreCase) || i.Path.Contains("gameserver", StringComparison.OrdinalIgnoreCase));
    }

    [Fact]
    public void Protected_runtime_detection_normalizes_paths()
    {
        var settings = new ConsoleSettings
        {
            RuntimeRoot = @"D:\1.05\server-runtime-ws\",
            ProtectedRuntimeRoots = { @"D:\1.05\server-runtime-ws" },
        };
        Assert.True(settings.IsProtectedRuntime());
        settings.RuntimeRoot = @"D:\1.05\releases\ws-release-20261201-v2\runtime";
        Assert.False(settings.IsProtectedRuntime());
        settings.SyncProtectedToRuntime();
        Assert.True(settings.IsProtectedRuntime());
        Assert.Single(settings.ProtectedRuntimeRoots);
    }

    [Fact]
    public void Json_path_uses_forward_slashes()
    {
        var p = ConsoleSettings.JsonPath(@"D:\1.05\releases\ws-release-20261201-v2\runtime");
        Assert.DoesNotContain('\\', p);
        Assert.StartsWith("D:/1.05/releases/", p);
    }

    [Fact]
    public void Endpoint_bindability_rejects_unassigned_public_ip()
    {
        Assert.True(EndpointConfig.IsLocallyBindable("127.0.0.1"));
        Assert.True(EndpointConfig.IsLocallyBindable("0.0.0.0"));
        Assert.False(EndpointConfig.IsLocallyBindable("8.8.8.8"));
        Assert.Contains("不能在本机绑定", EndpointConfig.BindabilityHint("8.155.140.129"));
        Assert.Null(EndpointConfig.BindabilityHint("127.0.0.1"));
        var suggested = EndpointConfig.SuggestIp();
        Assert.False(suggested.StartsWith("169.254.", StringComparison.Ordinal));
    }

    [Fact]
    public void Endpoint_sync_hint_detects_ws_compat_drift()
    {
        Directory.CreateDirectory(Path.Combine(root, "bin"));
        Directory.CreateDirectory(Path.Combine(root, "private"));
        File.WriteAllText(Path.Combine(root, "runtime-layout.json"),
            """
            {
              "ws_endpoint": "10.0.144.46:18701",
              "account_main_port": 8011,
              "backend_port": 8012,
              "account_alias": "127.0.0.1:8001",
              "native_endpoint_preserved": "127.0.0.1:8701"
            }
            """, new UTF8Encoding(false));
        File.WriteAllText(Path.Combine(root, "bin", "ws-compat.ini"),
            "[WS]\nListenAddress=127.0.0.1\nListenPort=18701\nBackendPort=8012\n", new UTF8Encoding(false));
        var settings = new ConsoleSettings { RuntimeRoot = root, Python = Python };
        var hint = EndpointConfig.EndpointSyncHint(settings);
        Assert.NotNull(hint);
        Assert.Contains("ListenAddress=127.0.0.1", hint);
        Assert.Contains("不一致", hint);
    }

    [Fact]
    public void Endpoint_config_updates_runtime_layout()
    {
        Directory.CreateDirectory(Path.Combine(root, "bin"));
        Directory.CreateDirectory(Path.Combine(root, "private"));
        File.WriteAllText(Path.Combine(root, "private", "appsettings.json"),
            """
            {
              "Listen": "0.0.0.0:8011",
              "BackendListen": "http://127.0.0.1:8012/",
              "Servers": [{
                "Id": "local1", "Enabled": true, "AreaId": 2, "GroupId": 3,
                "BackendKey": "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
              }]
            }
            """, new UTF8Encoding(false));
        File.WriteAllText(Path.Combine(root, "ws_runtime.py"), "print(1)\n");
        File.WriteAllText(Path.Combine(root, "runtime-layout.json"),
            """
            {
              "ws_endpoint": "127.0.0.1:18701",
              "account_main_port": 8011,
              "backend_port": 8012,
              "account_alias": "127.0.0.1:8001",
              "native_endpoint_preserved": "127.0.0.1:8701",
              "account_exe": "x",
              "account_config": "y"
            }
            """, new UTF8Encoding(false));
        var settings = new ConsoleSettings { RuntimeRoot = root, Python = Python };
        File.WriteAllText(Path.Combine(root, "bin", "ws-compat.ini"), "[WS]\nOpeningDate=2026-12-02\nTraceMovement=7\n[Other]\nListenAddress=keep-me\n");
        EndpointConfig.Apply(settings, new EndpointSnapshot
        {
            PublicIp = "10.0.0.8",
            WsPort = 18711,
            AccountPort = 8111,
            BackendPort = 8112,
            NativePort = 8711,
            NativeIp = "127.0.0.1",
        });
        var layout = RuntimeLayout.Load(settings);
        Assert.Equal("10.0.0.8:18711", layout!.WsEndpoint);
        Assert.Equal(8111, layout.AccountMainPort);
        Assert.Equal(8112, layout.BackendPort);
        var compat = File.ReadAllText(Path.Combine(root, "bin", "ws-compat.ini"));
        Assert.Contains("ListenAddress=0.0.0.0", compat);
        Assert.Contains("OpeningDate=2026-12-02", compat);
        Assert.Contains("TraceMovement=7", compat);
        Assert.Contains("[Other]\nListenAddress=keep-me", compat);
        Assert.Contains("10.0.0.8:18711", File.ReadAllText(Path.Combine(root, "private", "appsettings.json")));
        Assert.Contains("ListenPort=18711", compat);
        Assert.Contains("Area=2", compat);
        Assert.Contains("Group=3", compat);
        Assert.Contains("BackendPort=8112", compat);
    }

    [Fact]
    public void Python_finder_sees_configured_test_python()
    {
        Assert.True(PythonFinder.IsUsable(Python));
    }

    [Fact]
    public void Effective_db_prefers_console_mysql_override()
    {
        var global = Path.Combine(root, "bin", "globalconfig");
        Directory.CreateDirectory(global);
        File.WriteAllText(Path.Combine(global, "area_config.local.lua"),
            "szDBIPAddress = \"127.0.0.1\",\ndwDBPort = 33360,\nszDBAccount = 'cqyh_local',\nszDBPassword = 'secret',\n");
        var settings = new ConsoleSettings
        {
            RuntimeRoot = root,
            MysqlHost = "10.0.0.9",
            MysqlPort = 3307,
            MysqlUser = "u2",
            MysqlPassword = "p2",
        };
        var eff = DbConfig.Effective(settings);
        Assert.Equal("10.0.0.9", eff.Host);
        Assert.Equal(3307, eff.Port);
        Assert.Equal("u2", eff.Account);
        Assert.Equal("p2", eff.Password);
        Assert.True(DbConfig.IsLoopback("127.0.0.1"));
        Assert.False(DbConfig.IsLoopback("8.155.140.129"));
    }

    [Fact]
    public void LoadGameDb_merges_local_account_and_dbconfig_role_name()
    {
        var global = Path.Combine(root, "bin", "globalconfig");
        Directory.CreateDirectory(global);
        File.WriteAllText(Path.Combine(global, "area_config.local.lua"),
            "szDBIPAddress = \"127.0.0.1\",\ndwDBPort = 33360,\nszDBAccount = 'cqyh_local',\nszDBPassword = 'secret-local',\n");
        File.WriteAllText(Path.Combine(global, "dbconfig.lua"),
            "szDBIPAddress = \"127.0.0.1\",\ndwDBPort = 3306,\nszDBAccount = 'root',\nszDBPassword = '123456',\nszDBName = 'cqyh_name',\nszLogDBName = 'cqyh_name',\n");
        var settings = new ConsoleSettings { RuntimeRoot = root };
        var file = DbConfig.LoadGameDb(settings);
        Assert.Equal("127.0.0.1", file.Host);
        Assert.Equal(33360, file.Port);
        Assert.Equal("cqyh_local", file.Account);
        Assert.Equal("secret-local", file.Password);
        Assert.Equal("cqyh_name", file.RoleDb);
        Assert.Equal("cqyh_name", file.LogDb);
        Assert.Contains("area_config.local.lua", DbConfig.CredentialSourceHint(settings));
        Assert.Contains("dbconfig.lua", DbConfig.CredentialSourceHint(settings));
        Assert.Contains("console.json", DbConfig.CredentialSourceHint(settings));
        Assert.Contains("cqyh_local", DbConfig.DescribeReload(file));
        Assert.Contains("cqyh_name", DbConfig.DescribeReload(file));
    }

    [Fact]
    public void TestConnection_probes_even_when_inventory_says_not_running()
    {
        // Live CQYH2 / release twin on this machine — skip when the lab port is down.
        var runtime = @"C:\CQYH2\ws-release-20261201-v2\runtime";
        if (!Directory.Exists(runtime) || !Native.TcpListeners().ContainsKey(33360))
            return;
        var settings = new ConsoleSettings { RuntimeRoot = runtime };
        var cfg = DbConfig.LoadGameDb(settings) with { Host = "127.0.0.1", Port = 33360 };
        Assert.False(string.IsNullOrWhiteSpace(cfg.Account));
        var (ok, msg) = DbConfig.TestConnection(settings, cfg, mysqlProcessRunning: false);
        Assert.True(ok, msg);
        Assert.Contains("连通", msg, StringComparison.Ordinal);
    }

    [Fact]
    public void Mysql_inventory_discovers_vendor_and_install_hint()
    {
        var data = Path.Combine(root, "data", "mysql");
        Directory.CreateDirectory(data);
        var basedir = Path.Combine(root, "vendor", "mysql-test-winx64");
        Directory.CreateDirectory(Path.Combine(basedir, "bin"));
        File.WriteAllText(Path.Combine(basedir, "bin", "mysqld.exe"), "x");
        File.WriteAllText(Path.Combine(basedir, "bin", "mysql.exe"), "x");
        File.WriteAllText(Path.Combine(root, "control.py"), "pass\n");
        File.WriteAllText(Path.Combine(root, "my.ini"),
            "basedir=" + basedir.Replace('\\', '/') + "\n" +
            "datadir=" + data.Replace('\\', '/') + "\n" +
            "port=33461\n", new UTF8Encoding(false)); // avoid colliding with a live 33360 on the machine
        var global = Path.Combine(root, "bin", "globalconfig");
        Directory.CreateDirectory(global);
        File.WriteAllText(Path.Combine(global, "dbconfig.lua"),
            "szDBName = \"cqyh_role\",\nszLogDBName = \"cqyh_log\",\n", new UTF8Encoding(false));

        var settings = new ConsoleSettings { RuntimeRoot = root };
        var list = MysqlInventory.Discover(settings);
        Assert.NotEmpty(list);
        var cur = Assert.Single(list.Where(i => i.IsCurrentRuntime));
        Assert.True(cur.HasEngine);
        Assert.True(cur.HasMyIni);
        Assert.True(cur.HasDataDir);
        Assert.True(cur.HasControl);
        Assert.False(cur.Running);
        Assert.True(cur.CanStart);
        Assert.Equal(33461, cur.Port);
        Assert.Equal("cqyh_role", cur.RoleDb);
        Assert.Contains("mysqld.exe", cur.MysqldExe, StringComparison.OrdinalIgnoreCase);
        Assert.True(MysqlInventory.IsInstalledEnough(list));
    }

    [Fact]
    public void Mysql_inventory_prompts_install_when_engine_missing()
    {
        Directory.CreateDirectory(root);
        var settings = new ConsoleSettings { RuntimeRoot = root };
        var list = MysqlInventory.Discover(settings);
        var cur = Assert.Single(list.Where(i => i.IsCurrentRuntime));
        Assert.False(cur.HasEngine);
        Assert.False(cur.CanStart);
        Assert.Contains("未检测到数据库", cur.InstallHint);
        Assert.False(MysqlInventory.IsInstalledEnough(list));
    }

    [Fact]
    public async Task Runner_start_db_invokes_control_py()
    {
        Assert.True(File.Exists(Python), "Python not found: " + Python);
        File.WriteAllText(Path.Combine(root, "control.py"),
            "import sys\nprint('db-action ' + sys.argv[1], flush=True)\nsys.exit(0)\n",
            new UTF8Encoding(false));
        var runner = new LifecycleRunner(new ConsoleSettings { RuntimeRoot = root, Python = Python });
        var lines = new List<string>();
        runner.Line += l => { lock (lines) lines.Add(l); };

        Assert.Null(runner.CheckReady(LifecycleAction.StartDb));
        Assert.NotNull(runner.CheckReady(LifecycleAction.Start)); // still needs ws_runtime.py
        int code = await runner.RunAsync(LifecycleAction.StartDb);
        Assert.Equal(0, code);
        Assert.Contains(lines, l => l.Contains("control.py start-db"));
        Assert.Contains("db-action start-db", lines);
        Assert.Contains(runner.LastLines, l => l.Contains("db-action start-db"));
    }

    [Fact]
    public void Mysql_preflight_requires_control_hardcoded_mysqld()
    {
        var data = Path.Combine(root, "data", "mysql");
        Directory.CreateDirectory(data);
        var basedir = Path.Combine(root, "vendor", "mysql-other-winx64");
        Directory.CreateDirectory(Path.Combine(basedir, "bin"));
        File.WriteAllText(Path.Combine(basedir, "bin", "mysqld.exe"), "x");
        File.WriteAllText(Path.Combine(root, "control.py"), "pass\n");
        File.WriteAllText(Path.Combine(root, "my.ini"),
            "basedir=" + basedir.Replace('\\', '/') + "\n" +
            "datadir=" + data.Replace('\\', '/') + "\n" +
            "port=33463\n" +
            "log-error=" + Path.Combine(root, "logs", "mysql-error.log").Replace('\\', '/') + "\n",
            new UTF8Encoding(false));
        Directory.CreateDirectory(Path.Combine(root, "logs"));
        File.WriteAllText(Path.Combine(root, "logs", "mysql-error.log"), "boom line\n", new UTF8Encoding(false));

        var settings = new ConsoleSettings { RuntimeRoot = root, Python = Python };
        var inst = MysqlInventory.Inspect(root, "t", isCurrent: true);
        Assert.True(inst.HasEngine);
        var pre = MysqlPreflight.Evaluate(inst, settings, connectHost: "8.155.140.129");
        Assert.False(pre.CanLaunch);
        Assert.Contains(pre.Blocking, b => b.Contains("mysql-26.10.0-winx64", StringComparison.OrdinalIgnoreCase));
        Assert.Contains(pre.Warnings, w => w.Contains("8.155.140.129"));
        Assert.Contains("boom line", MysqlPreflight.ReadErrorLogTail(pre.ErrorLogPath));
        Assert.Contains("未能在时限内打开端口", MysqlPreflight.TranslateFailure("错误：Port 33463 did not open", pre));

        // Stale SHUTDOWN from an older attempt must not override a plain port-timeout failure.
        File.WriteAllText(pre.ErrorLogPath,
            "2026-01-01T00:00:00Z starting as process 1\n" +
            "ready for connections\n" +
            "Received SHUTDOWN from user root\n" +
            "2026-01-01T01:00:00Z starting as process 2\n" +
            "bad datadir\n",
            new UTF8Encoding(false));
        Assert.False(MysqlPreflight.CurrentAttemptHadRootShutdown(pre.ErrorLogPath, "Started mysql: PID 9124\n错误：Port 33463 did not open"));
        Assert.Contains("未能在时限内打开端口", MysqlPreflight.TranslateFailure("Started mysql: PID 9124\n错误：Port 33463 did not open", pre));

        // Stale-log marker from patched control.py must never be translated as root SHUTDOWN.
        var stale = "Started mysql: PID 9124\nERROR: mysql-error.log was NOT appended by this attempt\n----- STALE mysql-error.log tail -----\nready for connections\nReceived SHUTDOWN from user root\n";
        Assert.False(MysqlPreflight.CurrentAttemptHadRootShutdown(pre.ErrorLogPath, stale));
        Assert.Contains("没有往 mysql-error.log 追加", MysqlPreflight.TranslateFailure(stale, pre));

        File.WriteAllText(pre.ErrorLogPath,
            "2026-01-01T02:00:00Z starting as process 3\n" +
            "ready for connections. port: 33463\n" +
            "Received SHUTDOWN from user root. Shutting down mysqld\n",
            new UTF8Encoding(false));
        Assert.True(MysqlPreflight.CurrentAttemptHadRootShutdown(pre.ErrorLogPath, "Started mysql: PID 3\n错误：Port 33463 did not open"));
        Assert.Contains("正常 SHUTDOWN", MysqlPreflight.TranslateFailure("Started mysql: PID 3\n错误：Port 33463 did not open", pre));
    }

    [Fact]
    public void Mysql_preflight_passes_stock_vendor_layout()
    {
        var data = Path.Combine(root, "data", "mysql");
        Directory.CreateDirectory(data);
        var basedir = Path.Combine(root, "vendor", "mysql-26.10.0-winx64");
        Directory.CreateDirectory(Path.Combine(basedir, "bin"));
        Directory.CreateDirectory(Path.Combine(basedir, "share"));
        File.WriteAllText(Path.Combine(basedir, "bin", "mysqld.exe"), "x");
        File.WriteAllText(Path.Combine(root, "control.py"), "pass\n");
        File.WriteAllText(Path.Combine(root, "my.ini"),
            "basedir=" + basedir.Replace('\\', '/') + "\n" +
            "datadir=" + data.Replace('\\', '/') + "\n" +
            "port=33462\n", new UTF8Encoding(false));
        var settings = new ConsoleSettings { RuntimeRoot = root, Python = Python };
        var inst = MysqlInventory.Inspect(root, "t", isCurrent: true);
        Assert.False(inst.Running);
        var pre = MysqlPreflight.Evaluate(inst, settings, connectHost: "127.0.0.1");
        Assert.True(pre.CanLaunch, pre.Summary);
    }

    [Fact]
    public void Mysql_ini_fix_rewrites_stale_absolute_paths()
    {
        Directory.CreateDirectory(Path.Combine(root, "vendor", "mysql-26.10.0-winx64", "share"));
        Directory.CreateDirectory(Path.Combine(root, "logs"));
        var parent = Directory.GetParent(root)!.FullName;
        var data = Path.Combine(parent, "data", "mysql");
        Directory.CreateDirectory(data);
        File.WriteAllText(Path.Combine(root, "my.ini"),
            "[mysqld]\nbasedir=D:/old/ws/runtime/vendor/mysql-26.10.0-winx64\n" +
            "datadir=D:/old/ws/data/mysql\nport=33360\n" +
            "log-error=D:/old/ws/runtime/logs/mysql-error.log\n" +
            "pid-file=D:/old/ws/runtime/mysql.pid\n", new UTF8Encoding(false));
        var (changed, message, changes) = MysqlIniFix.EnsureLocalPaths(root);
        Assert.True(changed, message);
        Assert.NotEmpty(changes);
        Assert.Contains(changes, c => c.Contains("→", StringComparison.Ordinal));
        Assert.Contains("已自动校正 my.ini", message);
        var ini = DbConfig.LoadMysqlIni(new ConsoleSettings { RuntimeRoot = root });
        Assert.Equal(ConsoleSettings.Normalize(MysqlIniFix.ExpectedBasedir(root)), ConsoleSettings.Normalize(ini!.BaseDir));
        Assert.Equal(ConsoleSettings.Normalize(MysqlIniFix.ExpectedDatadir(root)), ConsoleSettings.Normalize(ini.DataDir));
        Assert.Equal(ConsoleSettings.Normalize(MysqlIniFix.ExpectedErrorLog(root)), ConsoleSettings.Normalize(ini.ErrorLog));
        Assert.NotEmpty(Directory.GetFiles(root, "my.ini.bak-*"));
        Assert.Null(MysqlIniFix.AlignRuntimePaths(root)); // second pass is no-op
    }

    [Fact]
    public void Mysql_ini_fix_rewrites_backslash_paths_to_forward_slashes()
    {
        // Same filesystem path, but Windows backslashes — MySQL would treat \r in \runtime as CR.
        Directory.CreateDirectory(Path.Combine(root, "vendor", "mysql-26.10.0-winx64", "share"));
        Directory.CreateDirectory(Path.Combine(root, "logs"));
        var parent = Directory.GetParent(root)!.FullName;
        var data = Path.Combine(parent, "data", "mysql");
        Directory.CreateDirectory(data);
        var basedir = Path.Combine(root, "vendor", "mysql-26.10.0-winx64");
        var error = Path.Combine(root, "logs", "mysql-error.log");
        var pid = Path.Combine(root, "mysql.pid");
        File.WriteAllText(Path.Combine(root, "my.ini"),
            "[mysqld]\r\nbasedir=" + basedir + "\r\n" +
            "datadir=" + data + "\r\nport=33360\r\n" +
            "log-error=" + error + "\r\n" +
            "pid-file=" + pid + "\r\n", new UTF8Encoding(false));
        Assert.True(MysqlIniFix.LooksCorrupted(root));
        Assert.False(MysqlIniFix.PathValuesMatch(basedir, MysqlIniFix.ToIni(basedir)));
        var (changed, message, changes) = MysqlIniFix.EnsureLocalPaths(root);
        Assert.True(changed, message);
        Assert.Contains(changes, c => c.Contains("basedir", StringComparison.OrdinalIgnoreCase));
        var text = File.ReadAllText(Path.Combine(root, "my.ini"), Encoding.UTF8);
        var body = text.Replace("\r\n", "\n", StringComparison.Ordinal);
        Assert.False(body.Contains('\\', StringComparison.Ordinal), body);
        Assert.Contains("basedir=" + MysqlIniFix.ToIni(basedir), body, StringComparison.OrdinalIgnoreCase);
        Assert.False(MysqlIniFix.LooksCorrupted(root));
        Assert.Null(MysqlIniFix.AlignRuntimePaths(root));
    }

    [Fact]
    public void ApplyRoots_auto_aligns_mysql_ini()
    {
        Directory.CreateDirectory(Path.Combine(root, "vendor", "mysql-26.10.0-winx64", "share"));
        Directory.CreateDirectory(Path.Combine(root, "logs"));
        var parent = Directory.GetParent(root)!.FullName;
        Directory.CreateDirectory(Path.Combine(parent, "data", "mysql"));
        File.WriteAllText(Path.Combine(root, "ws_runtime.py"), "pass\n", new UTF8Encoding(false));
        File.WriteAllText(Path.Combine(root, "my.ini"),
            "[mysqld]\nbasedir=D:/1.05/releases/old/runtime/vendor/mysql-26.10.0-winx64\n" +
            "datadir=D:/1.05/releases/old/data/mysql\nport=33360\n" +
            "log-error=D:/1.05/releases/old/runtime/logs/mysql-error.log\n" +
            "pid-file=D:/1.05/releases/old/runtime/mysql.pid\n", new UTF8Encoding(false));
        var settings = new ConsoleSettings();
        settings.ApplyRoots(root, parent, Python);
        var ini = DbConfig.LoadMysqlIni(settings);
        Assert.Equal(ConsoleSettings.Normalize(MysqlIniFix.ExpectedBasedir(root)), ConsoleSettings.Normalize(ini!.BaseDir));
        Assert.Equal(ConsoleSettings.Normalize(MysqlIniFix.ExpectedDatadir(root)), ConsoleSettings.Normalize(ini.DataDir));
    }

    [Fact]
    public void Shop_loader_reads_utf8_real_money_shop()
    {
        var setting = Path.Combine(root, "bin", "commonconfig", "setting");
        Directory.CreateDirectory(setting);
        var shop = Path.Combine(setting, "real_money_shop.txt");
        File.WriteAllText(shop,
            "ItemID\tItemCount\tPage\tFlag\tCurrentPrice\tOriginalPrice\tRenQi\tShowPos\tShowPic\tHotIndex\n" +
            "Both\tServer\tServer\tServer\tServer\tServer\tServer\tClient\tClient\tClient\n" +
            "1502103\t1\t1\t1\t38\t38\t1\t0\t0\t1\n", new UTF8Encoding(false));
        var rows = GameFiles.LoadShop(new ConsoleSettings { RuntimeRoot = root });
        Assert.Single(rows);
        Assert.Equal(1502103, rows[0].Id);
        Assert.Equal(38, rows[0].Price);
        GameFiles.SaveShopPrice(new ConsoleSettings { RuntimeRoot = root }, 1502103, 40);
        rows = GameFiles.LoadShop(new ConsoleSettings { RuntimeRoot = root });
        Assert.Equal(40, rows[0].Price);
    }

    [Fact]
    public void Account_deploy_rejects_hostfxr_beside_single_file()
    {
        var account = Path.Combine(root, "account");
        Directory.CreateDirectory(account);
        var bundled = AccountServerFallback.ResolveBundledAccountDir();
        Assert.NotNull(bundled);
        File.Copy(Path.Combine(bundled!, "WsAccountServer.exe"), Path.Combine(account, "WsAccountServer.exe"), true);
        File.WriteAllText(Path.Combine(account, AccountServerFallback.MarkerFileName), "1\n", new UTF8Encoding(false));
        File.WriteAllText(Path.Combine(account, "hostfxr.dll"), "x", new UTF8Encoding(false));

        var probe = AccountServerRuntime.Inspect(root);
        Assert.False(probe.Runnable, "hostfxr beside single-file must block start");
        Assert.NotNull(AccountServerRuntime.MissingRuntimeBlockReason(root));
        var verify = AccountServerFallback.VerifyDeployedAccount(account, runSelfTest: false);
        Assert.False(verify.Ok);
        Assert.Contains("hostfxr", verify.Detail);
    }

    [Fact]
    public void Account_deploy_from_bundled_clears_hostfxr_and_self_test()
    {
        File.WriteAllText(Path.Combine(root, "ws_runtime.py"), "print(1)\n", new UTF8Encoding(false));
        var account = Path.Combine(root, "account");
        Directory.CreateDirectory(account);
        File.WriteAllText(Path.Combine(account, "hostfxr.dll"), "stale", new UTF8Encoding(false));
        File.WriteAllBytes(Path.Combine(account, "WsAccountServer.exe"), new byte[1024]);

        var settings = new ConsoleSettings { RuntimeRoot = root, ReleaseRoot = "", Python = Python };
        var (ok, message) = AccountServerFallback.DeployToRuntime(settings);
        Assert.True(ok, message);
        Assert.False(File.Exists(Path.Combine(account, "hostfxr.dll")));
        Assert.True(AccountServerFallback.IsQualifiedAccountPackage(account));
        Assert.Null(AccountServerRuntime.MissingRuntimeBlockReason(root));
        var bundled = AccountServerFallback.ResolveBundledAccountDir();
        Assert.NotNull(bundled);
        var verify = AccountServerFallback.VerifyDeployedAccount(account, runSelfTest: true);
        Assert.True(verify.Ok, verify.Detail);
    }

    [Fact]
    public void Account_runtime_detects_broken_hybrid_and_self_contained()
    {
        var account = Path.Combine(root, "account");
        Directory.CreateDirectory(account);
        File.WriteAllText(Path.Combine(account, "WsAccountServer.exe"), "x", new UTF8Encoding(false));
        File.WriteAllText(Path.Combine(account, "hostfxr.dll"), "x", new UTF8Encoding(false));
        File.WriteAllText(
            Path.Combine(account, "WsAccountServer.runtimeconfig.json"),
            """
            {
              "runtimeOptions": {
                "tfm": "net8.0",
                "framework": { "name": "Microsoft.NETCore.App", "version": "8.0.0" }
              }
            }
            """, new UTF8Encoding(false));

        var broken = AccountServerRuntime.Inspect(root);
        Assert.Equal(AccountServerRuntime.Kind.BrokenHybrid, broken.Kind);
        Assert.False(broken.Runnable);
        var block = AccountServerRuntime.MissingRuntimeBlockReason(root);
        Assert.NotNull(block);
        Assert.Contains("No frameworks were found", block);

        File.Delete(Path.Combine(account, "hostfxr.dll"));
        File.WriteAllText(
            Path.Combine(account, "WsAccountServer.runtimeconfig.json"),
            """
            {
              "runtimeOptions": {
                "tfm": "net8.0",
                "includedFrameworks": [
                  { "name": "Microsoft.NETCore.App", "version": "8.0.15" }
                ]
              }
            }
            """, new UTF8Encoding(false));
        File.WriteAllText(Path.Combine(account, "coreclr.dll"), "x", new UTF8Encoding(false));
        File.WriteAllText(Path.Combine(account, "System.Private.CoreLib.dll"), "x", new UTF8Encoding(false));

        var sc = AccountServerRuntime.Inspect(root);
        Assert.Equal(AccountServerRuntime.Kind.SelfContained, sc.Kind);
        Assert.True(sc.Runnable);
        Assert.Null(AccountServerRuntime.MissingRuntimeBlockReason(root));
        Assert.True(AccountServerRuntime.IsSelfContainedPackage(account));
    }

    [Fact]
    public void Server_ps1_fixer_rewrites_codex_hardcoded_python()
    {
        var runtime = Path.Combine(root, "rt");
        Directory.CreateDirectory(runtime);
        File.WriteAllText(Path.Combine(runtime, "server.ps1"),
            "param([string]$Action='Status')\n" +
            "& 'C:\\Users\\Administrator\\.cache\\codex-runtimes\\codex-primary-runtime\\dependencies\\python\\python.exe' " +
            "(Join-Path $PSScriptRoot 'control.py') ($Action.ToLowerInvariant())\n",
            new UTF8Encoding(false));
        var settings = new ConsoleSettings
        {
            RuntimeRoot = runtime,
            Python = Python,
        };
        Assert.True(ServerPs1Fixer.ScriptLooksHardCodedCodex(runtime));
        var (changed, message) = ServerPs1Fixer.Ensure(settings);
        Assert.True(changed, message);
        Assert.Contains("重写", message);
        var path = Path.Combine(runtime, "server.ps1");
        Assert.True(ServerPs1Fixer.TryParseFile(path, out var err), err);
        var text = File.ReadAllText(path);
        Assert.False(ServerPs1Fixer.ContainsHardCodedCodexPython(text));
        Assert.Contains("Resolve-CqyhPython", text);
        Assert.False(Regex.IsMatch(text, @"['""][^'""]*codex-runtimes[^'""]*python\.exe['""]",
            RegexOptions.IgnoreCase));
        foreach (var ch in text) Assert.True(ch <= 127, "script must stay ASCII for PS 5.1");
    }

    [Fact]
    public void Account_source_is_console_bundled_only()
    {
        var settings = new ConsoleSettings
        {
            RuntimeRoot = root,
            ReleaseRoot = @"C:\CQYH2\ws-release-20261201-v2",
            Python = Python,
        };
        var source = AccountServerFallback.FindSourceAccountDir(settings);
        Assert.NotNull(source);
        var norm = ConsoleSettings.Normalize(source!);
        Assert.Contains("BundledAccountServer", norm, StringComparison.OrdinalIgnoreCase);
        Assert.False(norm.Contains(@"\CQYH2\", StringComparison.OrdinalIgnoreCase));
        Assert.False(norm.Contains(@"\AccountServer\", StringComparison.OrdinalIgnoreCase));
    }

    [Fact]
    public void Account_fallback_deploy_unlocks_public_entry_start()
    {
        File.WriteAllText(Path.Combine(root, "ws_runtime.py"), "print(1)\n", new UTF8Encoding(false));
        File.WriteAllText(Path.Combine(root, "runtime-layout.json"),
            """
            {
              "ws_endpoint": "8.155.140.129:18701",
              "account_main_port": 8011,
              "backend_port": 8012,
              "account_alias": "127.0.0.1:8001",
              "native_endpoint_preserved": "127.0.0.1:8701",
              "account_exe": "x",
              "account_config": "y"
            }
            """, new UTF8Encoding(false));

        var settings = new ConsoleSettings { RuntimeRoot = root, ReleaseRoot = "", Python = Python };
        Assert.False(AccountServerFallback.SupportsAnyFallback(root));
        var blocked = AccountServerFallback.MissingFallbackBlockReason(root, "8.155.140.129");
        Assert.NotNull(blocked);
        Assert.Contains("0.0.0.0 回退", blocked);

        Assert.NotNull(AccountServerFallback.ResolveBundledAccountDir());

        var (ok, message) = AccountServerFallback.DeployToRuntime(settings);
        Assert.True(ok, message);
        Assert.True(AccountServerFallback.SupportsAnyFallback(root));
        Assert.True(File.Exists(Path.Combine(root, "account", AccountServerFallback.MarkerFileName)));
        Assert.True(File.Exists(Path.Combine(root, "account", "WsAccountServer.exe")));
        Assert.Null(AccountServerFallback.MissingFallbackBlockReason(root, "8.155.140.129"));

        var runner = new LifecycleRunner(settings);
        Assert.Null(runner.CheckReady(LifecycleAction.Start));

        var layout = File.ReadAllText(Path.Combine(root, "runtime-layout.json"));
        Assert.Contains("account/WsAccountServer.exe", layout.Replace('\\', '/'));
    }

    [Fact]
    public void MysqlPortApply_writes_ini_and_lua_ports()
    {
        var runtime = Path.Combine(root, "runtime");
        var global = Path.Combine(runtime, "bin", "globalconfig");
        Directory.CreateDirectory(global);
        File.WriteAllText(Path.Combine(runtime, "my.ini"),
            "[mysqld]\nport=33360\nbasedir=C:/x\ndatadir=C:/y\n", new UTF8Encoding(false));
        File.WriteAllText(Path.Combine(global, "area_config.local.lua"),
            "DB = {\n  dwDBPort = 33360,\n  dwLogDBPort = 33360,\n  dwSlaverDBPort = 33360,\n  dwSlaverLogDBPort = 33360,\n}\n",
            new UTF8Encoding(false));
        File.WriteAllText(Path.Combine(global, "dbconfig.lua"),
            "DBConfig = {\n\tdwPort = 8501,\n\tdwDBPort = 3306,\n\tdwLogDBPort = 3306,\n\tdwSlaverDBPort = 3306,\n\tdwSlaverLogDBPort = 3306,\n}\n",
            new UTF8Encoding(false));

        var result = MysqlPortApply.ApplyToRuntime(runtime, 33361);
        Assert.True(result.Ok, result.Message);
        Assert.Equal(33360, result.OldPort);
        Assert.Equal(33361, result.NewPort);

        var ini = File.ReadAllText(Path.Combine(runtime, "my.ini"));
        Assert.Contains("port=33361", ini);
        Assert.DoesNotContain("port=33360", ini);

        var area = File.ReadAllText(Path.Combine(global, "area_config.local.lua"));
        Assert.Contains("dwDBPort = 33361", area);
        Assert.Contains("dwLogDBPort = 33361", area);

        var dbc = File.ReadAllText(Path.Combine(global, "dbconfig.lua"));
        Assert.Contains("dwDBPort = 33361", dbc);
        Assert.Contains("dwPort = 8501", dbc); // DBServer listen port untouched
        Assert.Equal(33361, PortConfig.ReadLuaInt(Path.Combine(global, "area_config.local.lua"), "dwDBPort"));
    }
}

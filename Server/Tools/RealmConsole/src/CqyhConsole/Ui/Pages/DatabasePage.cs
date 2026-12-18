using System.Diagnostics;
using CqyhConsole.Core;

namespace CqyhConsole.Ui.Pages;

public sealed class DatabasePage : PageBase
{
    readonly Label title;
    readonly Panel tipBar;
    readonly Label tipSummary;
    readonly Label tipDetail;
    readonly Button tipToggle;
    readonly DataGridView instanceGrid;
    readonly Button refreshInstances;
    readonly Button startDb;
    readonly Button forceStartDb;
    readonly TextBox hostBox;
    readonly NumericUpDown portBox;
    readonly TextBox userBox;
    readonly TextBox passwordBox;
    readonly Label testResult;
    readonly RichTextBox startLog;
    readonly DataGridView grid;
    bool seeded;
    bool tipsExpanded;
    string tipDetailText = "";
    List<MysqlInstance> instances = new();
    string? selectedId;
    string? lastAutoAlignedRoot;
    /// <summary>Last explicit TestConnection / adopt probe. Null = not tried yet this session.</summary>
    bool? lastConnectOk;
    bool suppressSelectionEvents;
    bool backgroundBusy;
    int backgroundSeq;
    int connectProbeSeq;
    MysqlPreflightResult? cachedPreflight;
    string? cachedRealRoot;
    const int BackgroundTimeoutMs = 4000;

    public DatabasePage(ConsoleApp app) : base(app)
    {
        // Compact tip strip (collapsed by default) so the instance table + start button stay first-screen.
        tipBar = new Panel
        {
            AutoSize = true,
            AutoSizeMode = AutoSizeMode.GrowAndShrink,
            BackColor = Theme.WarnBack,
            Padding = new Padding(10, 8, 10, 8),
            Margin = new Padding(0, 0, 0, 10),
            MinimumSize = new Size(640, 0),
        };
        tipBar.Paint += (_, e) =>
        {
            using var p = new Pen(Theme.WarnLine);
            e.Graphics.DrawRectangle(p, 0, 0, tipBar.Width - 1, tipBar.Height - 1);
        };
        var tipFlow = new FlowLayoutPanel
        {
            AutoSize = true,
            AutoSizeMode = AutoSizeMode.GrowAndShrink,
            FlowDirection = FlowDirection.TopDown,
            WrapContents = false,
            Dock = DockStyle.Top,
            BackColor = Color.Transparent,
            Margin = new Padding(0),
            Padding = new Padding(0),
        };
        var tipHead = new FlowLayoutPanel
        {
            AutoSize = true,
            WrapContents = false,
            FlowDirection = FlowDirection.LeftToRight,
            BackColor = Color.Transparent,
            Margin = new Padding(0),
            Padding = new Padding(0),
        };
        tipToggle = Theme.Ghost("说明 ▾");
        tipToggle.Margin = new Padding(0, 0, 8, 0);
        tipToggle.Click += (_, _) => ToggleTips();
        tipSummary = new Label
        {
            AutoSize = true,
            ForeColor = Theme.WarnText,
            Font = Theme.Body,
            MaximumSize = new Size(920, 0),
            Text = "本页可单独启库；Host 用 127.0.0.1。点「说明」展开细节。",
        };
        tipHead.Controls.Add(tipToggle);
        tipHead.Controls.Add(tipSummary);
        tipDetail = new Label
        {
            AutoSize = true,
            ForeColor = Theme.WarnText,
            Font = Theme.Small,
            MaximumSize = new Size(1000, 0),
            Margin = new Padding(0, 6, 0, 0),
            Visible = false,
            Text = "",
        };
        tipFlow.Controls.Add(tipHead);
        tipFlow.Controls.Add(tipDetail);
        tipBar.Controls.Add(tipFlow);
        Add(tipBar);
        Wrap(tipSummary);
        Wrap(tipDetail);

        var (listCard, listBody) = MakeCard(null);
        title = new Label { AutoSize = true, Font = Theme.H3, ForeColor = Theme.Ink, Margin = new Padding(0, 0, 0, 8) };
        listBody.Controls.Add(title);
        listBody.Controls.Add(new Label
        {
            Text = "本机实例（刷新时探测端口/进程）。系统 3306 ≠ 发布包库（常 33360）。",
            AutoSize = true, ForeColor = Theme.Muted, Font = Theme.Small, Margin = new Padding(0, 0, 0, 6),
        });

        instanceGrid = Theme.Grid();
        instanceGrid.Dock = DockStyle.Top;
        instanceGrid.Height = 132;
        instanceGrid.MinimumSize = new Size(640, 132);
        instanceGrid.MaximumSize = new Size(4096, 132);
        instanceGrid.MultiSelect = false;
        instanceGrid.SelectionMode = DataGridViewSelectionMode.FullRowSelect;
        instanceGrid.Columns.AddRange(
            Theme.Col("来源", 140),
            Theme.Col("状态", 120),
            Theme.Col("端口", 70),
            Theme.Col("角色库", 120),
            Theme.Col("basedir", 260),
            Theme.Col("datadir", 260),
            Theme.Col("runtime", 280, fill: true, mono: true));
        instanceGrid.SelectionChanged += (_, _) => OnInstanceSelectionChanged();
        listBody.Controls.Add(instanceGrid);

        refreshInstances = Theme.Ghost("刷新实例");
        var fixIni = Theme.Ghost("校正 my.ini 路径");
        startDb = Theme.Ok("启动对应数据库");
        forceStartDb = Theme.Ghost("结束占用并启动");
        refreshInstances.Click += (_, _) => { ReloadInstances(App.Snapshot); App.RequestRefresh(); };
        fixIni.Click += (_, _) => FixIniPaths(confirm: true);
        startDb.Click += async (_, _) => await StartSelectedDb(force: false);
        forceStartDb.Click += async (_, _) => await StartSelectedDb(force: true);
        listBody.Controls.Add(ButtonRow(refreshInstances, fixIni, startDb, forceStartDb));
        Add(listCard);

        var (card, body) = MakeCard(null);
        body.Controls.Add(new Label
        {
            Text = "连接参数（测试 / 查询）",
            AutoSize = true, Font = Theme.H3, ForeColor = Theme.Ink, Margin = new Padding(0, 0, 0, 8),
        });

        var form = new TableLayoutPanel { ColumnCount = 4, AutoSize = true, Dock = DockStyle.Top };
        form.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute, 70));
        form.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 40));
        form.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute, 70));
        form.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 40));
        hostBox = new TextBox { Dock = DockStyle.Fill, Font = Theme.Mono };
        portBox = new NumericUpDown { Minimum = 1, Maximum = 65535, Value = 33360, Dock = DockStyle.Left, Width = 100, Font = Theme.Mono };
        userBox = new TextBox { Dock = DockStyle.Fill, Font = Theme.Mono };
        passwordBox = new TextBox { Dock = DockStyle.Fill, Font = Theme.Mono, UseSystemPasswordChar = true };
        hostBox.TextChanged += (_, _) => UpdateTipBar();
        form.Controls.Add(new Label { Text = "主机", AutoSize = true, Anchor = AnchorStyles.Left }, 0, 0);
        form.Controls.Add(hostBox, 1, 0);
        form.Controls.Add(new Label { Text = "库端口", AutoSize = true, Anchor = AnchorStyles.Left }, 2, 0);
        form.Controls.Add(portBox, 3, 0);
        portBox.ValueChanged += (_, _) => UpdateTipBar();
        form.Controls.Add(new Label { Text = "账号", AutoSize = true, Anchor = AnchorStyles.Left }, 0, 1);
        form.Controls.Add(userBox, 1, 1);
        form.Controls.Add(new Label { Text = "密码", AutoSize = true, Anchor = AnchorStyles.Left }, 2, 1);
        form.Controls.Add(passwordBox, 3, 1);
        body.Controls.Add(form);

        testResult = new Label { AutoSize = true, ForeColor = Theme.Ink, Margin = new Padding(0, 8, 0, 0), MaximumSize = new Size(1000, 0) };
        var credentialHint = Theme.Hint(DbConfig.CredentialSourceHint(App.Settings));
        credentialHint.MaximumSize = new Size(1000, 0);
        body.Controls.Add(credentialHint);

        var test = Theme.Ok("测试连接");
        var save = Theme.Ghost("保存到 console.json");
        var applyPort = Theme.Ok("应用端口到区服");
        var suggestPort = Theme.Ghost("建议 " + MysqlPortApply.SuggestedAlternate);
        var reload = Theme.Ok("从区服配置重载");
        var fixHost = Theme.Ghost("改回本机 127.0.0.1");
        var openIni = Theme.Ghost("打开 my.ini");
        var openLog = Theme.Ghost("打开错误日志");
        var openData = Theme.Ghost("打开 datadir");
        var goPower = Theme.Ghost("去开关页启服");
        test.Click += (_, _) => RunTest(showFailureDialog: true);
        save.Click += (_, _) => SaveOverride();
        applyPort.Click += (_, _) => ApplyPortToZone();
        suggestPort.Click += (_, _) => SuggestAlternatePort();
        reload.Click += (_, _) => ReloadFromAreaConfig();
        fixHost.Click += (_, _) =>
        {
            hostBox.Text = "127.0.0.1";
            var inst = SelectedOrCurrent();
            if (inst != null && inst.Port is >= 1 and <= 65535)
                portBox.Value = inst.Port;
            UpdateTipBar();
            testResult.Text = "已改回本机 127.0.0.1。建议点「保存到 console.json」，再用「测试连接」。";
            testResult.ForeColor = Theme.Ready;
        };
        openIni.Click += (_, _) => Open(SelectedOrCurrent()?.MyIni ?? Path.Combine(App.Settings.RuntimeRoot, "my.ini"));
        openLog.Click += (_, _) =>
        {
            var root = SelectedOrCurrent()?.RuntimeRoot ?? App.Settings.RuntimeRoot;
            var ini = DbConfig.LoadMysqlIni(new ConsoleSettings { RuntimeRoot = root });
            Open(string.IsNullOrWhiteSpace(ini?.ErrorLog) ? Path.Combine(root, "logs", "mysql-error.log") : ini!.ErrorLog);
        };
        openData.Click += (_, _) =>
        {
            var inst = SelectedOrCurrent();
            if (inst != null && !string.IsNullOrWhiteSpace(inst.Datadir))
                Open(inst.Datadir);
            else
            {
                var ini = DbConfig.LoadMysqlIni(App.Settings);
                Open(ini?.DataDir ?? "");
            }
        };
        goPower.Click += (_, _) =>
        {
            if (FindForm() is MainForm main) main.ShowPage("power");
        };
        body.Controls.Add(ButtonRow(test, save, applyPort, suggestPort));
        body.Controls.Add(ButtonRow(reload, fixHost, goPower, openIni, openLog, openData));
        body.Controls.Add(Theme.Hint("换库端口：改「库端口」→「应用端口到区服」（写 my.ini + area_config.local.lua + dbconfig.lua + console.json）。33360 被占时点「建议 33361」。"));
        body.Controls.Add(testResult);

        body.Controls.Add(new Label
        {
            Text = "启动输出（失败时会附带 mysql-error.log 末尾）",
            AutoSize = true, Font = Theme.Small, ForeColor = Theme.Muted, Margin = new Padding(0, 10, 0, 4),
        });
        startLog = new RichTextBox
        {
            Height = 120,
            MinimumSize = new Size(640, 100),
            MaximumSize = new Size(4096, 160),
            ReadOnly = true,
            BorderStyle = BorderStyle.FixedSingle,
            BackColor = Theme.LogBack,
            ForeColor = Theme.LogText,
            Font = Theme.Mono,
            WordWrap = true,
            DetectUrls = false,
            ScrollBars = RichTextBoxScrollBars.Vertical,
        };
        body.Controls.Add(startLog);
        Add(card);

        // No fill:true here — a Percent row would eat leftover height and kill page AutoScroll.
        grid = Theme.Grid();
        grid.Height = 220;
        grid.MinimumSize = new Size(640, 180);
        grid.MaximumSize = new Size(4096, 320);
        grid.Columns.AddRange(
            Theme.Col("项", 160),
            Theme.Col("值", 700, fill: true, mono: true));
        Add(grid);
    }

    void ToggleTips()
    {
        tipsExpanded = !tipsExpanded;
        tipDetail.Visible = tipsExpanded && tipDetailText.Length > 0;
        tipToggle.Text = tipsExpanded ? "说明 ▴" : "说明 ▾";
        tipBar.PerformLayout();
        Root.PerformLayout();
    }

    void UpdateTipBar(bool mysqlUp = true, bool missingInstall = false, string? installText = null)
    {
        var host = hostBox.Text.Trim();
        bool badHost = host.Length > 0 && !DbConfig.IsLoopback(host);
        var lines = new List<string>
        {
            "可单独「启动对应数据库」（control.py start-db），不必整区启服。",
            "启库成功后不要点「开关→正常停止」——那会用 root 把刚启的库关掉。",
            "玩家入口公网 IP ≠ MySQL Host；本机库保持 127.0.0.1。",
            "系统 MySQL(3306) 与发布包库(常 33360) 不是同一套。",
            "若日志里进程路径是 D:\\1.05\\releases\\... 而顶部目录是 C:\\CQYH2\\...：后者多为 junction，指向同一份目录，不是又指错盘。",
            "my.ini 路径必须用正斜杠 C:/.../runtime/...；反斜杠会让 MySQL 把 \\r 当成回车截断 runtime。",
            "库已在跑且能测连时：只点「接管/测连」或「测试连接」，不要点「结束占用」。",
        };
        if (missingInstall && !string.IsNullOrWhiteSpace(installText))
            lines.Insert(0, installText!);
        if (!mysqlUp && !missingInstall)
            lines.Insert(0, "本区发布包 MySQL（端口 " + (int)portBox.Value + "）未运行——请先点绿色「启动对应数据库」，成功后再「测试连接」。");
        if (badHost)
            lines.Insert(0, "当前 Host=" + host + " 不是本机回环。发布包 MySQL 通常只监听 127.0.0.1，请改回 127.0.0.1。");

        tipDetailText = string.Join("\n", lines.Select(l => "· " + l));
        tipDetail.Text = tipDetailText;
        tipDetail.Visible = tipsExpanded && tipDetailText.Length > 0;

        if (missingInstall)
            tipSummary.Text = "未检测到可用数据库安装，点「说明」查看安装提示。";
        else if (!mysqlUp)
            tipSummary.Text = "发布包库未运行：先点下方「启动对应数据库」，再「测试连接」。";
        else if (badHost)
            tipSummary.Text = "Host 不是 127.0.0.1，本机库测连会失败。点「改回本机 127.0.0.1」。";
        else
            tipSummary.Text = "库已运行时可直接「测试连接」。启库用 start-db；「正常停止」会关库。";
    }

    public override void Bind(RuntimeSnapshot s)
    {
        var sw = Stopwatch.StartNew();
        // CRITICAL: never block UI — no sync mysql client, AutoAlign, Discover AllDirectories,
        // DetectForeignMysql, Preflight.Evaluate, or TcpListeners here.
        if (!seeded) SeedFromConfig(forceFile: false);

        title.Text = s.AreaName + " · 本机数据库实例";
        var mysql = s["mysql"];
        var dbserver = s["dbserver"];
        bool mysqlUp = mysql?.Alive == true || SelectedOrCurrent()?.Running == true;

        // Paint from cache immediately so the page is scrollable/clickable within ~1s.
        bool missingInstall = instances.Count > 0 && !MysqlInventory.IsInstalledEnough(instances);
        UpdateTipBar(
            mysqlUp: mysqlUp,
            missingInstall: missingInstall,
            installText: missingInstall
                ? (instances.FirstOrDefault(i => i.IsCurrentRuntime)?.InstallHint
                   ?? instances.FirstOrDefault()?.InstallHint
                   ?? "未检测到数据库，请安装。")
                : null);
        UpdateStartButtonLight();
        PaintDetailGridFast(s, SelectedOrCurrent(), mysql, dbserver);

        if (instances.Count == 0)
            testResult.Text = string.IsNullOrEmpty(testResult.Text) ? "后台枚举实例中（界面可操作）…" : testResult.Text;

        // Never run Discover/Preflight/测连 while start-db holds the runner — it races lock/port checks.
        if (App.Runner.Busy)
        {
            if (sw.ElapsedMilliseconds >= 50)
                App.AppendRun("database-page Bind UI " + sw.ElapsedMilliseconds + "ms → skip bg（启库中）");
            return;
        }

        if (sw.ElapsedMilliseconds >= 50 || instances.Count == 0)
            App.AppendRun("database-page Bind UI " + sw.ElapsedMilliseconds + "ms → 后台探测");
        QueueBackgroundWork(s, runConnectProbe: lastConnectOk == null);
    }

    void PaintDetailGridFast(RuntimeSnapshot s, MysqlInstance? selected, ServiceStatus? mysql, ServiceStatus? dbserver)
    {
        var probe = selected != null
            ? new ConsoleSettings { RuntimeRoot = selected.RuntimeRoot }
            : App.Settings;
        // LoadMysqlIni / LoadGameDb are local file reads — cheap enough for first paint.
        var ini = DbConfig.LoadMysqlIni(probe);
        var file = DbConfig.LoadGameDb(App.Settings);
        var eff = CurrentFormConfig(file);
        PaintDetailGrid(s, selected, ini, file, eff, mysql, dbserver, preflight: cachedPreflight, realRoot: cachedRealRoot);
    }

    void PaintDetailGrid(
        RuntimeSnapshot s,
        MysqlInstance? selected,
        MysqlIni? ini,
        GameDbConfig file,
        GameDbConfig eff,
        ServiceStatus? mysql,
        ServiceStatus? dbserver,
        MysqlPreflightResult? preflight,
        string? realRoot)
    {
        grid.Rows.Clear();
        if (selected != null)
        {
            grid.Rows.Add("选中实例", selected.Label + (selected.IsCurrentRuntime ? "（当前）" : ""));
            grid.Rows.Add("进程状态", selected.StatusText);
            grid.Rows.Add("目录显示", selected.RuntimeRoot);
            if (!string.IsNullOrEmpty(realRoot) &&
                !string.Equals(ConsoleSettings.Normalize(realRoot), ConsoleSettings.Normalize(selected.RuntimeRoot), StringComparison.OrdinalIgnoreCase))
                grid.Rows.Add("真实路径(junction)", realRoot);
            grid.Rows.Add("完整 basedir", string.IsNullOrEmpty(selected.Basedir) ? "—" : selected.Basedir);
            grid.Rows.Add("完整 datadir", string.IsNullOrEmpty(selected.Datadir) ? "—" : selected.Datadir);
            grid.Rows.Add("mysqld（探测）", string.IsNullOrEmpty(selected.MysqldExe) ? "未找到" : selected.MysqldExe);
            if (preflight != null)
            {
                grid.Rows.Add("mysqld（start-db）", File.Exists(preflight.ControlMysqldPath) ? preflight.ControlMysqldPath : "缺失 ← " + preflight.ControlMysqldPath);
                grid.Rows.Add("control.py", selected.HasControl ? selected.ControlPy : "未找到");
                grid.Rows.Add("启动前检查", preflight.Summary);
                grid.Rows.Add("错误日志", preflight.ErrorLogPath);
            }
            else
            {
                grid.Rows.Add("control.py", selected.HasControl ? selected.ControlPy : "未找到");
                grid.Rows.Add("启动前检查", "后台探测中…");
            }
            if (!string.IsNullOrEmpty(selected.InstallHint))
                grid.Rows.Add("安装提示", selected.InstallHint);
        }
        grid.Rows.Add("MySQL 进程（当前区）", mysql?.Alive == true ? "运行中 PID " + mysql.Pid : "未运行");
        grid.Rows.Add("DBServer", dbserver?.Alive == true ? "运行中 PID " + dbserver.Pid : "未运行");
        grid.Rows.Add("测试将使用", eff.Host + ":" + eff.Port + " / " + (string.IsNullOrEmpty(eff.Account) ? "—" : eff.Account));
        grid.Rows.Add("区服文件默认", file.Host + ":" + file.Port + " / " + (string.IsNullOrEmpty(file.Account) ? "—" : file.Account));
        grid.Rows.Add("角色库 / 日志库", (file.RoleDb.Length == 0 ? "—" : file.RoleDb) + " / " + (file.LogDb.Length == 0 ? "—" : file.LogDb));
        grid.Rows.Add("my.ini port", ini?.Port.ToString() ?? "—");
        grid.Rows.Add("charset", string.IsNullOrEmpty(ini?.Charset) ? "—" : ini!.Charset);
        grid.Rows.Add("配置来源", string.IsNullOrEmpty(file.SourceFile) ? "—" : file.SourceFile);
        grid.Rows.Add("mysql.exe", string.IsNullOrEmpty(selected?.MysqlExe) ? "（后台探测）" : selected!.MysqlExe);
        grid.Rows.Add("console 覆盖", DbConfig.HasOverride(App.Settings) ? "已启用（见上方输入框）" : "未覆盖，用区服文件");
        if (!string.IsNullOrEmpty(file.RoleDb) && file.RoleDb.Equals("cqyh_name", StringComparison.OrdinalIgnoreCase))
            grid.Rows.Add("多区提醒", "当前库名仍是 cqyh_name。多区共用会互相清档，独立开区前先拆库。");
        grid.ClearSelection();
    }

    void QueueBackgroundWork(RuntimeSnapshot s, bool runConnectProbe)
    {
        if (backgroundBusy) return;
        if (App.Runner.Busy) return;
        backgroundBusy = true;
        int seq = Interlocked.Increment(ref backgroundSeq);
        var settings = App.Settings;
        var selectedIdCopy = selectedId;
        var host = hostBox.Text.Trim();
        var port = (int)portBox.Value;
        var user = userBox.Text.Trim();
        var password = passwordBox.Text;
        var alignRoot = settings.RuntimeRoot;
        var lastAligned = lastAutoAlignedRoot;
        if (runConnectProbe)
            testResult.Text = "后台测连中（不阻塞界面）…";

        _ = Task.Run(() =>
        {
            var total = Stopwatch.StartNew();
            string? alignMsg = null;
            List<string> alignChanges = new();
            List<string> foreign = new();
            MysqlPreflightResult? pre = null;
            string? realRoot = null;
            List<MysqlInstance>? discovered = null;
            (bool Ok, string Message)? probe = null;
            bool abortedBusy = false;

            try
            {
                if (App.Runner.Busy)
                {
                    abortedBusy = true;
                    App.AppendRun("database-page bg aborted（启库中）");
                    return (alignMsg, alignChanges, foreign, pre, realRoot, discovered, probe, seq, abortedBusy);
                }

                var t0 = Stopwatch.StartNew();
                if (!string.Equals(lastAligned, ConsoleSettings.Normalize(alignRoot), StringComparison.OrdinalIgnoreCase))
                {
                    var align = MysqlIniFix.EnsureLocalPaths(alignRoot);
                    if (align.Changed)
                    {
                        alignMsg = align.Message;
                        alignChanges = align.Changes;
                    }
                }
                App.AppendRun("database-page bg EnsureLocalPaths " + t0.ElapsedMilliseconds + "ms");

                if (App.Runner.Busy)
                {
                    abortedBusy = true;
                    App.AppendRun("database-page bg aborted after align（启库中）");
                    return (alignMsg, alignChanges, foreign, pre, realRoot, discovered, probe, seq, abortedBusy);
                }

                t0.Restart();
                discovered = MysqlInventory.Discover(settings, s);
                App.AppendRun("database-page bg Discover " + t0.ElapsedMilliseconds + "ms n=" + discovered.Count);

                var selected = discovered.FirstOrDefault(i => selectedIdCopy != null &&
                                                             string.Equals(i.Id, selectedIdCopy, StringComparison.OrdinalIgnoreCase))
                               ?? discovered.FirstOrDefault(i => i.IsCurrentRuntime)
                               ?? discovered.FirstOrDefault();

                if (App.Runner.Busy)
                {
                    abortedBusy = true;
                    // Keep discovered so UI can still refresh instance rows after start finishes next Bind.
                    App.AppendRun("database-page bg aborted after Discover（启库中）");
                    return (alignMsg, alignChanges, foreign, pre, realRoot, discovered, probe, seq, abortedBusy);
                }

                t0.Restart();
                foreign = MysqlPreflight.DetectForeignMysql();
                App.AppendRun("database-page bg DetectForeign " + t0.ElapsedMilliseconds + "ms");

                if (selected != null)
                {
                    t0.Restart();
                    pre = MysqlPreflight.Evaluate(selected, settings, host);
                    realRoot = Native.FinalPath(selected.RuntimeRoot);
                    App.AppendRun("database-page bg Preflight " + t0.ElapsedMilliseconds + "ms");
                }

                if (runConnectProbe && selected != null)
                {
                    t0.Restart();
                    var probeSettings = new ConsoleSettings
                    {
                        RuntimeRoot = selected.RuntimeRoot,
                        Python = settings.Python,
                        MysqlHost = settings.MysqlHost,
                        MysqlPort = settings.MysqlPort,
                        MysqlUser = settings.MysqlUser,
                        MysqlPassword = settings.MysqlPassword,
                    };
                    var file = DbConfig.LoadGameDb(probeSettings);
                    var cfg = file with
                    {
                        Host = string.IsNullOrWhiteSpace(host) ? (file.Host.Length > 0 ? file.Host : "127.0.0.1") : host,
                        Port = port > 0 ? port : (file.Port > 0 ? file.Port : selected.Port),
                        Account = string.IsNullOrWhiteSpace(user) ? file.Account : user,
                        Password = string.IsNullOrEmpty(password) ? file.Password : password,
                    };
                    bool mysqlUp = selected.Running || s["mysql"]?.Alive == true;
                    var connectTask = Task.Run(() => DbConfig.TestConnection(probeSettings, cfg, mysqlProcessRunning: mysqlUp));
                    if (connectTask.Wait(BackgroundTimeoutMs))
                        probe = connectTask.Result;
                    else
                        probe = (false, "测连超时（" + BackgroundTimeoutMs + "ms），界面未阻塞；可再点「测试连接」");
                    App.AppendRun("database-page bg TestConnection " + t0.ElapsedMilliseconds + "ms ok=" + (probe?.Ok == true));
                }
            }
            catch (Exception ex)
            {
                App.AppendRun("database-page bg failed: " + ex.Message);
            }

            App.AppendRun("database-page bg total " + total.ElapsedMilliseconds + "ms");
            return (alignMsg, alignChanges, foreign, pre, realRoot, discovered, probe, seq, abortedBusy);
        }).ContinueWith(t =>
        {
            if (IsDisposed) return;
            void Apply()
            {
                backgroundBusy = false;
                if (!t.IsCompletedSuccessfully) return;
                var (alignMsg, alignChanges, foreign, pre, realRoot, discovered, probe, seqDone, abortedBusy) = t.Result;
                if (seqDone != backgroundSeq) return;
                if (abortedBusy)
                {
                    // Do not clobber UI mid start-db; next Bind after unlock will refresh.
                    return;
                }

                if (!string.IsNullOrEmpty(alignMsg))
                {
                    lastAutoAlignedRoot = ConsoleSettings.Normalize(alignRoot);
                    AppendStartLog(alignMsg);
                    foreach (var c in alignChanges) AppendStartLog("  " + c);
                }
                else if (!string.Equals(lastAutoAlignedRoot, ConsoleSettings.Normalize(alignRoot), StringComparison.OrdinalIgnoreCase))
                    lastAutoAlignedRoot = ConsoleSettings.Normalize(alignRoot);

                if (discovered != null)
                {
                    suppressSelectionEvents = true;
                    try { ApplyDiscoveredInstances(discovered); }
                    finally { suppressSelectionEvents = false; }
                }

                if (pre != null) cachedPreflight = pre;
                if (realRoot != null) cachedRealRoot = realRoot;

                var selected = SelectedOrCurrent();
                bool missingInstall = !MysqlInventory.IsInstalledEnough(instances);
                string? installText = null;
                if (missingInstall)
                {
                    installText = (instances.FirstOrDefault(i => i.IsCurrentRuntime)?.InstallHint
                                   ?? instances.FirstOrDefault()?.InstallHint
                                   ?? "未检测到数据库，请安装。") +
                                  (foreign.Count > 0 ? " " + foreign[0] : "") +
                                  " 也可核对顶部「目录与入口」是否指向含 vendor\\mysql 的 release/runtime。";
                }
                else if (foreign.Count > 0)
                    installText = foreign[0];

                var mysql = s["mysql"];
                bool mysqlUp = selected?.Running == true || mysql?.Alive == true;
                UpdateTipBar(mysqlUp: mysqlUp, missingInstall: missingInstall || (foreign.Count > 0 && missingInstall), installText: installText);
                if (!missingInstall && foreign.Count > 0 && installText != null && mysqlUp)
                {
                    tipDetailText = "· " + installText + "\n" + tipDetailText;
                    tipDetail.Text = tipDetailText;
                }

                PaintDetailGridFast(s, selected, mysql, s["dbserver"]);
                UpdateStartButton();

                if (probe != null)
                {
                    lastConnectOk = probe.Value.Ok;
                    testResult.Text = (probe.Value.Ok ? "成功：" : "失败：") + probe.Value.Message;
                    testResult.ForeColor = probe.Value.Ok ? Theme.Ready : Theme.Bad;
                    UpdateStartButton();
                }
            }

            if (InvokeRequired) BeginInvoke(Apply);
            else Apply();
        }, TaskScheduler.Default);
    }

    void ApplyDiscoveredInstances(List<MysqlInstance> discovered)
    {
        var keep = selectedId;
        instances = discovered;
        instanceGrid.Rows.Clear();
        foreach (var i in instances)
        {
            var idx = instanceGrid.Rows.Add(
                i.Label + (i.IsCurrentRuntime ? " ★" : ""),
                i.StatusText,
                i.Port.ToString(),
                string.IsNullOrEmpty(i.RoleDb) ? "—" : i.RoleDb,
                string.IsNullOrEmpty(i.Basedir) ? "—" : i.Basedir,
                string.IsNullOrEmpty(i.Datadir) ? "—" : i.Datadir,
                i.RuntimeRoot);
            instanceGrid.Rows[idx].Tag = i.Id;
        }

        if (instances.Count == 0) return;

        int select = -1;
        if (!string.IsNullOrEmpty(keep))
        {
            for (int r = 0; r < instanceGrid.Rows.Count; r++)
            {
                if (string.Equals(instanceGrid.Rows[r].Tag as string, keep, StringComparison.OrdinalIgnoreCase))
                {
                    select = r;
                    break;
                }
            }
        }
        if (select < 0)
        {
            select = instances.FindIndex(i => i.IsCurrentRuntime);
            if (select < 0) select = 0;
        }
        if (select >= 0 && select < instanceGrid.Rows.Count)
        {
            instanceGrid.ClearSelection();
            instanceGrid.Rows[select].Selected = true;
            selectedId = instanceGrid.Rows[select].Tag as string;
        }
    }

    void ReloadInstances(RuntimeSnapshot? s)
    {
        // Keep button responsive: discover off UI thread.
        if (s != null)
            QueueBackgroundWork(s, runConnectProbe: false);
        else if (App.Snapshot != null)
            QueueBackgroundWork(App.Snapshot, runConnectProbe: false);
        else
        {
            testResult.Text = "无快照，稍后再刷新实例";
            testResult.ForeColor = Theme.Wait;
        }
    }

    void OnInstanceSelectionChanged()
    {
        if (suppressSelectionEvents) return;
        if (instanceGrid.SelectedRows.Count == 0) return;
        selectedId = instanceGrid.SelectedRows[0].Tag as string;
        var inst = SelectedOrCurrent();
        if (inst != null && inst.Port is >= 1 and <= 65535)
            portBox.Value = inst.Port;
        // Reseed Host/账号/密码 from the selected runtime's area_config so test/start match that row.
        if (inst != null && Directory.Exists(inst.RuntimeRoot))
        {
            var probe = new ConsoleSettings { RuntimeRoot = inst.RuntimeRoot };
            var file = DbConfig.LoadGameDb(probe);
            if (!string.IsNullOrWhiteSpace(file.Host)) hostBox.Text = file.Host;
            if (file.Port is >= 1 and <= 65535) portBox.Value = file.Port;
            if (!string.IsNullOrWhiteSpace(file.Account)) userBox.Text = file.Account;
            if (!string.IsNullOrEmpty(file.Password)) passwordBox.Text = file.Password;
        }
        lastConnectOk = null;
        cachedPreflight = null;
        // Never sync-test on selection — Bind re-select used to freeze the page here.
        UpdateStartButtonLight();
        if (App.Snapshot != null)
            PaintDetailGridFast(App.Snapshot, inst, App.Snapshot["mysql"], App.Snapshot["dbserver"]);
    }

    MysqlInstance? SelectedOrCurrent()
    {
        if (!string.IsNullOrEmpty(selectedId))
            return instances.FirstOrDefault(i => string.Equals(i.Id, selectedId, StringComparison.OrdinalIgnoreCase));
        return instances.FirstOrDefault(i => i.IsCurrentRuntime) ?? instances.FirstOrDefault();
    }

    bool PortOccupied(MysqlInstance inst)
    {
        if (inst.Port is < 1 or > 65535) return false;
        try { return Native.TcpListeners().ContainsKey(inst.Port); }
        catch { return inst.Running; }
    }

    /// <summary>UI-thread safe: no Evaluate / TcpListeners / netstat.</summary>
    void UpdateStartButtonLight()
    {
        bool busy = App.Runner.Busy;
        var inst = SelectedOrCurrent();
        if (inst == null)
        {
            startDb.Enabled = false;
            startDb.Text = "启动对应数据库";
            forceStartDb.Enabled = false;
            forceStartDb.Text = "结束占用并启动";
            return;
        }
        if (!inst.HasEngine)
        {
            startDb.Enabled = false;
            startDb.Text = "未检测到数据库";
            forceStartDb.Enabled = false;
            forceStartDb.Text = "结束占用并启动";
            return;
        }
        bool occupied = inst.Running || App.Snapshot?["mysql"]?.Alive == true;
        bool connectOk = lastConnectOk == true;
        if (busy)
        {
            forceStartDb.Enabled = false;
            forceStartDb.Text = "启库进行中…";
            startDb.Enabled = false;
            startDb.Text = "启库进行中…";
            return;
        }
        if (connectOk)
        {
            startDb.Enabled = true;
            startDb.Text = "已接管/已连接";
            forceStartDb.Enabled = true;
            forceStartDb.Text = "结束占用并重启";
            return;
        }
        if (occupied)
        {
            startDb.Enabled = true;
            startDb.Text = lastConnectOk == false ? "重新测连/接管" : "已在运行（接管/测连）";
            forceStartDb.Enabled = true;
            forceStartDb.Text = "结束占用并启动";
            return;
        }
        startDb.Enabled = inst.CanStart;
        startDb.Text = inst.CanStart ? "启动对应数据库" : "无法启动（见检查）";
        forceStartDb.Enabled = inst.HasEngine && inst.HasMyIni && inst.HasDataDir && inst.HasControl;
        forceStartDb.Text = "结束占用并启动";
    }

    void UpdateStartButton()
    {
        // Prefer cached preflight from background; never call Evaluate on the UI thread from Bind.
        bool busy = App.Runner.Busy;
        var inst = SelectedOrCurrent();
        if (inst == null || !inst.HasEngine)
        {
            UpdateStartButtonLight();
            return;
        }

        var pre = cachedPreflight;
        bool occupied = inst.Running || (pre?.AlreadyHealthy == true) || App.Snapshot?["mysql"]?.Alive == true;
        bool connectOk = lastConnectOk == true;

        if (busy)
        {
            forceStartDb.Enabled = false;
            forceStartDb.Text = "启库进行中…";
            startDb.Enabled = occupied;
            startDb.Text = occupied
                ? (connectOk ? "已接管/已连接" : "端口占用中（可测连）")
                : "启库进行中…";
            return;
        }

        if (connectOk)
        {
            startDb.Enabled = true;
            startDb.Text = "已接管/已连接";
            forceStartDb.Enabled = true;
            forceStartDb.Text = "结束占用并重启";
            return;
        }

        if (occupied)
        {
            startDb.Enabled = true;
            startDb.Text = lastConnectOk == false ? "重新测连/接管" : "已在运行（接管/测连）";
            forceStartDb.Enabled = true;
            forceStartDb.Text = "结束占用并启动";
            return;
        }

        if (pre != null)
        {
            startDb.Enabled = pre.CanLaunch;
            startDb.Text = pre.CanLaunch ? "启动对应数据库" : "无法启动（见检查）";
            bool portBlocked = pre.Blocking.Any(b => b.Contains("端口", StringComparison.Ordinal) && b.Contains("占用", StringComparison.Ordinal));
            forceStartDb.Enabled = portBlocked || !pre.CanLaunch || (inst.HasEngine && inst.HasMyIni && inst.HasDataDir && inst.HasControl);
            forceStartDb.Text = "结束占用并启动";
            return;
        }

        UpdateStartButtonLight();
    }

    void AppendStartLog(string text)
    {
        if (startLog.TextLength == 0)
            startLog.Text = text;
        else
            startLog.AppendText(Environment.NewLine + text);
        startLog.SelectionStart = startLog.TextLength;
        startLog.ScrollToCaret();
    }

    void AutoAlignCurrentRuntime(bool log)
    {
        var root = SelectedOrCurrent()?.RuntimeRoot ?? App.Settings.RuntimeRoot;
        if (string.IsNullOrWhiteSpace(root) || !Directory.Exists(root)) return;
        bool sameRoot = string.Equals(lastAutoAlignedRoot, ConsoleSettings.Normalize(root), StringComparison.OrdinalIgnoreCase);
        var (changed, message, changes) = MysqlIniFix.EnsureLocalPaths(root);
        if (!changed)
        {
            if (!sameRoot) lastAutoAlignedRoot = ConsoleSettings.Normalize(root);
            return;
        }
        lastAutoAlignedRoot = ConsoleSettings.Normalize(root);
        if (!log) return;
        AppendStartLog(message);
        foreach (var c in changes) AppendStartLog("  " + c);
        App.AppendRun(FlattenLog(message));
    }

    static string FlattenLog(string text) =>
        text.Replace("\r\n", " | ", StringComparison.Ordinal).Replace("\n", " | ", StringComparison.Ordinal);

    void FixIniPaths(bool confirm)
    {
        var inst = SelectedOrCurrent();
        var root = inst?.RuntimeRoot ?? App.Settings.RuntimeRoot;
        var tips = MysqlIniFix.DiagnosePaths(root);
        if (confirm && tips.Count == 0)
        {
            var (changedNow, messageNow, _) = MysqlIniFix.EnsureLocalPaths(root);
            MessageBox.Show(this,
                changedNow ? messageNow : "当前 my.ini 路径看起来已对齐，无需校正。",
                "校正 my.ini", MessageBoxButtons.OK, MessageBoxIcon.Information);
            return;
        }
        if (confirm)
        {
            if (MessageBox.Show(this,
                    "将把 my.ini 的 basedir/datadir/log-error/pid-file 改成当前目录布局：\n" + root +
                    "\n\n发现：\n- " + string.Join("\n- ", tips.Take(4)) +
                    "\n\n会先备份 my.ini。继续？",
                    "校正 my.ini 路径",
                    MessageBoxButtons.YesNo, MessageBoxIcon.Question, MessageBoxDefaultButton.Button2) != DialogResult.Yes)
                return;
        }

        var (changed, message, changes) = MysqlIniFix.EnsureLocalPaths(root);
        AppendStartLog(message);
        foreach (var c in changes) AppendStartLog("  " + c);
        if (changed)
        {
            lastAutoAlignedRoot = ConsoleSettings.Normalize(root);
            App.AppendRun(FlattenLog(message));
        }
        if (confirm)
            MessageBox.Show(this, message + (changes.Count == 0 ? "" : "\n\n" + string.Join("\n", changes)),
                "校正 my.ini", MessageBoxButtons.OK, MessageBoxIcon.Information);
        App.RequestRefresh();
    }

    async Task MarkAdoptedSuccess(string message, bool clearLog = true)
    {
        if (clearLog) startLog.Clear();
        AppendStartLog(message);
        EnsureFormCredentialsFromSelected();
        if (!DbConfig.IsLoopback(hostBox.Text.Trim()))
        {
            hostBox.Text = "127.0.0.1";
            AppendStartLog("已自动把测试 Host 改回 127.0.0.1。");
        }
        testResult.Text = "已在运行（已接管），正在测试连接…";
        testResult.ForeColor = Theme.Ready;
        UpdateTipBar(mysqlUp: true);
        RunTest(showFailureDialog: true);
        UpdateStartButton();
        await Task.CompletedTask;
    }

    void EnsureFormCredentialsFromSelected()
    {
        var inst = SelectedOrCurrent();
        if (inst == null || !Directory.Exists(inst.RuntimeRoot)) return;
        var probe = new ConsoleSettings { RuntimeRoot = inst.RuntimeRoot };
        var file = DbConfig.LoadGameDb(probe);
        if (string.IsNullOrWhiteSpace(hostBox.Text) || !DbConfig.IsLoopback(hostBox.Text.Trim()))
            hostBox.Text = string.IsNullOrWhiteSpace(file.Host) ? "127.0.0.1" : file.Host;
        if (inst.Port is >= 1 and <= 65535)
            portBox.Value = inst.Port;
        else if (file.Port is >= 1 and <= 65535)
            portBox.Value = file.Port;
        if (string.IsNullOrWhiteSpace(userBox.Text) && !string.IsNullOrWhiteSpace(file.Account))
            userBox.Text = file.Account;
        if (string.IsNullOrEmpty(passwordBox.Text) && !string.IsNullOrEmpty(file.Password))
            passwordBox.Text = file.Password;
    }

    async Task StartSelectedDb(bool force)
    {
        var inst = SelectedOrCurrent();
        if (inst == null)
        {
            MessageBox.Show(this, "没有可选的数据库实例。", "无法启动数据库", MessageBoxButtons.OK, MessageBoxIcon.Warning);
            return;
        }

        var (iniChanged, iniMsg, iniChanges) = MysqlIniFix.EnsureLocalPaths(inst.RuntimeRoot);
        if (iniChanged)
        {
            lastAutoAlignedRoot = ConsoleSettings.Normalize(inst.RuntimeRoot);
            AppendStartLog(iniMsg);
            foreach (var c in iniChanges) AppendStartLog("  " + c);
            App.AppendRun(FlattenLog(iniMsg));
        }
        else
            AppendStartLog("my.ini 已对齐当前目录，直接启动。");
        var (ctrlUpdated, ctrlMsg) = MysqlIniFix.EnsureUpdatedControlPy(inst.RuntimeRoot, App.Settings.ReleaseRoot);
        AppendStartLog(ctrlMsg);
        ReloadInstances(null);
        inst = SelectedOrCurrent() ?? inst;

        // Concurrent click while another start-db holds the runner lock.
        if (App.Runner.Busy)
        {
            ReloadInstances(null);
            inst = SelectedOrCurrent() ?? inst;
            var busyPre = MysqlPreflight.Evaluate(inst, App.Settings, hostBox.Text);
            if (busyPre.AlreadyHealthy || inst.Running)
            {
                await MarkAdoptedSuccess(
                    "启库操作进行中，但端口已有本区健康库 —— 直接「已在运行（已接管）」，无需再点强制/结束占用。");
                return;
            }
            AppendStartLog("已有启库/停库在进行。请等待结束；若库其实已在跑，结束后点「接管/测连」或「测试连接」，不要连点强制。");
            testResult.Text = "启库进行中，请稍候。";
            testResult.ForeColor = Theme.Wait;
            MessageBox.Show(this,
                "已有启动或停止在进行。\n\n若数据库本就在跑：等当前操作结束后点「已在运行（接管/测连）」或「测试连接」。\n不要连续点「结束占用」。",
                "请稍候", MessageBoxButtons.OK, MessageBoxIcon.Information);
            UpdateStartButton();
            return;
        }

        var pre = MysqlPreflight.Evaluate(inst, App.Settings, hostBox.Text);
        // Healthy instance: always adopt. Never kill a pingable zone mysqld via the force button.
        if (pre.AlreadyHealthy)
        {
            if (force)
            {
                AppendStartLog("检测到本区健康 mysqld 已在监听 —— 改为「接管」，不执行结束占用。");
                AppendStartLog(pre.AdoptMessage ?? "");
            }
            await MarkAdoptedSuccess(pre.AdoptMessage ?? "已在运行（已接管）。端口已有本区健康 mysqld，不再启动第二个。");
            return;
        }
        if (!force && !pre.CanLaunch)
        {
            var msg = "启动前检查未通过：\n\n- " + string.Join("\n- ", pre.Blocking);
            if (pre.Warnings.Count > 0)
                msg += "\n\n提示：\n- " + string.Join("\n- ", pre.Warnings.Take(3));
            msg += "\n\n仅当测连失败/僵死占用时才点「结束占用并启动」。若库本就在跑，请点「接管/测连」或「测试连接」。";
            startLog.Clear();
            AppendStartLog(msg);
            MessageBox.Show(this, msg, "无法启动数据库", MessageBoxButtons.OK, MessageBoxIcon.Warning);
            return;
        }

        var name = App.Snapshot?.AreaName ?? "本区";
        if (force && lastConnectOk == true)
        {
            if (MessageBox.Show(this,
                    "当前测连是成功的。结束占用会关掉正在用的库再重启。\n\n若只是要确认能连，请取消并点「已接管/已连接」或「测试连接」。\n\n仍要结束占用并重启？",
                    "确认结束占用",
                    MessageBoxButtons.YesNo, MessageBoxIcon.Warning, MessageBoxDefaultButton.Button2) != DialogResult.Yes)
                return;
        }

        var ask = force
            ? "将结束占用端口 " + inst.Port + " 的全部相关 mysqld（含父/子进程），等待端口空闲后再启动，并自动测连。\n\n" +
              "目录：" + inst.RuntimeRoot +
              "\n\n确认强制结束并启动？"
            : "启动 " + name + " 对应的发布包 MySQL？\n\n目录：" + inst.RuntimeRoot +
              "\nmysqld：" + pre.ControlMysqldPath +
              "\n端口：" + inst.Port +
              "\n\n仅调用 control.py start-db，不会拉起游戏服。期间请勿关闭本工具。";
        if (!force && pre.Warnings.Count > 0)
            ask += "\n\n注意：\n- " + string.Join("\n- ", pre.Warnings.Take(2));
        if (!(force && lastConnectOk == true) &&
            MessageBox.Show(this, ask, force ? "结束占用并启动" : "启动数据库确认",
                MessageBoxButtons.YesNo, MessageBoxIcon.Question, MessageBoxDefaultButton.Button2) != DialogResult.Yes)
            return;

        startLog.Clear();
        AppendStartLog(force ? "结束占用并启动（先杀父/子 mysqld，确认端口空闲后再 launch）…" : "开始启动…");
        void OnLine(string line)
        {
            if (IsDisposed) return;
            if (InvokeRequired) { BeginInvoke(() => OnLine(line)); return; }
            AppendStartLog(line);
        }
        App.RunLogAppended += OnLine;
        App.AppendRun((force ? "强制" : "") + "启动数据库 " + inst.RuntimeRoot);
        UpdateStartButton();
        App.RequestRefresh();
        int code;
        try
        {
            code = await App.Runner.RunAsync(LifecycleAction.StartDb, inst.RuntimeRoot, force: force);
        }
        catch (InvalidOperationException ex) when (ex.Message.Contains("已有启动", StringComparison.Ordinal))
        {
            App.RunLogAppended -= OnLine;
            ReloadInstances(null);
            inst = SelectedOrCurrent() ?? inst;
            var again = MysqlPreflight.Evaluate(inst, App.Settings, hostBox.Text);
            if (again.AlreadyHealthy || inst.Running)
            {
                await MarkAdoptedSuccess("并发点击被互斥挡住，但库已在运行 —— 按「已在运行（已接管）」处理。");
                App.RequestRefresh();
                return;
            }
            App.AppendRun("启动数据库没有执行：" + ex.Message);
            AppendStartLog("异常：" + ex.Message + "（请等待当前启库结束；若已在跑则点接管/测连）");
            testResult.Text = "启库进行中，请稍候后再点接管/测连。";
            testResult.ForeColor = Theme.Wait;
            App.RequestRefresh();
            UpdateStartButton();
            return;
        }
        catch (Exception ex)
        {
            App.AppendRun("启动数据库没有执行：" + ex.Message);
            AppendStartLog("异常：" + ex.Message);
            // Last chance: port may already be healthy from a prior instance.
            ReloadInstances(null);
            inst = SelectedOrCurrent() ?? inst;
            var fallback = MysqlPreflight.Evaluate(inst, App.Settings, hostBox.Text);
            if (fallback.AlreadyHealthy || inst.Running)
            {
                await MarkAdoptedSuccess("启动命令未跑完，但端口已有本区健康库 —— 按接管成功。");
                App.RunLogAppended -= OnLine;
                App.RequestRefresh();
                return;
            }
            testResult.Text = "启动失败：" + ex.Message;
            testResult.ForeColor = Theme.Bad;
            App.RunLogAppended -= OnLine;
            App.RequestRefresh();
            return;
        }
        finally
        {
            App.RunLogAppended -= OnLine;
        }

        // Live re-probe (do not wait for async RefreshNow); avoids stale「未运行」.
        await Task.Delay(500);
        var fresh = await Task.Run(() => RuntimeStatus.Take(App.Settings, App.Runner.Busy));
        App.SetSnapshot(fresh);
        ReloadInstances(fresh);
        App.RequestRefresh();

        var output = string.Join(Environment.NewLine, App.Runner.LastLines);
        inst = SelectedOrCurrent() ?? inst;
        bool portUp = inst.Running || Native.TcpListeners().ContainsKey(inst.Port);
        bool adoptLine = output.Contains("已接管", StringComparison.Ordinal)
                         || output.Contains("adopted as success", StringComparison.OrdinalIgnoreCase)
                         || output.Contains("不再启动第二个", StringComparison.Ordinal);

        if (code == 0 || (portUp && (adoptLine || output.Contains("Bind on TCP/IP port", StringComparison.OrdinalIgnoreCase))))
        {
            await Task.Delay(400);
            fresh = await Task.Run(() => RuntimeStatus.Take(App.Settings, App.Runner.Busy));
            App.SetSnapshot(fresh);
            ReloadInstances(fresh);
            inst = SelectedOrCurrent() ?? inst;
            bool stillUp = inst.Running || Native.TcpListeners().ContainsKey(inst.Port);
            if (stillUp)
            {
                if (code != 0)
                    AppendStartLog("启动命令虽返回失败，但端口 " + inst.Port + " 已有本区库在听 —— 按「已在运行（已接管）」处理，不再报失败。");
                await MarkAdoptedSuccess(code == 0
                    ? "启动/接管成功，端口仍在监听。"
                    : "已在运行（已接管）。原先的 Bind 失败是因为再次双开；现库可连。",
                    clearLog: false);
                return;
            }
            if (code == 0)
            {
                var translated = MysqlPreflight.TranslateFailure(
                    output + Environment.NewLine + "opened port then dropped after start-db returned",
                    pre);
                AppendStartLog("—— 启动后端口未保持 ——");
                AppendStartLog(translated);
                testResult.Text = "启动命令返回成功，但端口随后被关掉（多半是「正常停止」/stop 脚本）。";
                testResult.ForeColor = Theme.Bad;
                MessageBox.Show(this,
                    translated + "\n\n错误日志：\n" + pre.ErrorLogPath,
                    "启动数据库失败", MessageBoxButtons.OK, MessageBoxIcon.Error);
                UpdateStartButton();
                UpdateTipBar(mysqlUp: false);
                return;
            }
        }

        var translatedFail = MysqlPreflight.TranslateFailure(output, pre);
        var tail = MysqlPreflight.ReadErrorLogTail(pre.ErrorLogPath, 30);
        AppendStartLog("—— 失败说明 ——");
        AppendStartLog(translatedFail);
        AppendStartLog("—— 错误日志路径 ——");
        AppendStartLog(pre.ErrorLogPath);
        AppendStartLog("—— 错误日志末尾 ——");
        AppendStartLog(tail);
        testResult.Text = "启动数据库失败。请看本页「启动输出」和错误日志：" + pre.ErrorLogPath;
        testResult.ForeColor = Theme.Bad;
        MessageBox.Show(this,
            translatedFail + "\n\n错误日志：\n" + pre.ErrorLogPath + "\n\n（详细输出已写在本页启动输出框）",
            "启动数据库失败", MessageBoxButtons.OK, MessageBoxIcon.Error);
        UpdateTipBar(mysqlUp: false);
        UpdateStartButton();
    }

    void SeedFromConfig(bool forceFile)
    {
        // Prefer the selected grid instance (CQYH2) over console.json's possibly different RuntimeRoot.
        var inst = SelectedOrCurrent();
        var probe = inst != null
            ? new ConsoleSettings { RuntimeRoot = inst.RuntimeRoot, MysqlHost = App.Settings.MysqlHost, MysqlPort = App.Settings.MysqlPort, MysqlUser = App.Settings.MysqlUser, MysqlPassword = App.Settings.MysqlPassword }
            : App.Settings;
        var file = DbConfig.LoadGameDb(probe);
        var eff = forceFile ? file : DbConfig.Effective(probe);
        hostBox.Text = string.IsNullOrWhiteSpace(eff.Host) ? "127.0.0.1" : eff.Host;
        int port = inst?.Port is >= 1 and <= 65535 ? inst.Port : (eff.Port <= 0 ? 33360 : eff.Port);
        portBox.Value = Math.Clamp(port, 1, 65535);
        userBox.Text = eff.Account;
        passwordBox.Text = eff.Password;
        seeded = true;
    }

    void ReloadFromAreaConfig()
    {
        seeded = false;
        SeedFromConfig(forceFile: true);
        UpdateTipBar();
        var inst = SelectedOrCurrent();
        var probe = inst != null ? new ConsoleSettings { RuntimeRoot = inst.RuntimeRoot } : App.Settings;
        var file = DbConfig.LoadGameDb(probe);
        var msg = DbConfig.DescribeReload(file);
        if (!DbConfig.IsLoopback(hostBox.Text.Trim()))
        {
            msg += "\n提示：Host 不是 127.0.0.1。本机发布包库通常应填 127.0.0.1（未自动改写区服 lua）。";
            testResult.ForeColor = Theme.Wait;
        }
        else
            testResult.ForeColor = Theme.Ready;
        testResult.Text = msg;
        RunTest(showFailureDialog: false);
        UpdateStartButton();
    }

    GameDbConfig CurrentFormConfig(GameDbConfig file) => file with
    {
        Host = hostBox.Text.Trim(),
        Port = (int)portBox.Value,
        Account = userBox.Text.Trim(),
        Password = passwordBox.Text,
    };

    void SaveOverride()
    {
        try
        {
            App.Settings.SetMysqlOverride(hostBox.Text, (int)portBox.Value, userBox.Text, passwordBox.Text);
            testResult.Text = "已保存到 console.json（mysql 字段）。未改写 area_config.local.lua。要同步写区服请用「应用端口到区服」。";
            testResult.ForeColor = Theme.Ready;
            App.AppendRun("已保存 MySQL 连接覆盖 " + hostBox.Text.Trim() + ":" + (int)portBox.Value);
            App.RequestRefresh();
        }
        catch (Exception ex)
        {
            MessageBox.Show(this, ex.Message, "保存失败", MessageBoxButtons.OK, MessageBoxIcon.Error);
        }
    }

    void SuggestAlternatePort()
    {
        testResult.Text = "正在检查空闲端口…";
        testResult.ForeColor = Theme.Wait;
        _ = Task.Run(() =>
        {
            int suggested = MysqlPortApply.FindFreePortNear(MysqlPortApply.SuggestedAlternate);
            bool free = !MysqlPortApply.IsPortListening(suggested);
            return (suggested, free);
        }).ContinueWith(t =>
        {
            if (IsDisposed || !t.IsCompletedSuccessfully) return;
            void Apply()
            {
                var (suggested, free) = t.Result;
                portBox.Value = Math.Clamp(suggested, portBox.Minimum, portBox.Maximum);
                testResult.Text = free
                    ? "已填入空闲端口 " + suggested + "。点「应用端口到区服」写入配置，再启动/测连。"
                    : "已填入 " + suggested + "（检测占用失败，请人工确认）。点「应用端口到区服」写入。";
                testResult.ForeColor = free ? Theme.Ready : Theme.Wait;
            }
            if (InvokeRequired) BeginInvoke(Apply);
            else Apply();
        }, TaskScheduler.Default);
    }

    void ApplyPortToZone()
    {
        int newPort = (int)portBox.Value;
        if (newPort is < 1 or > 65535)
        {
            MessageBox.Show(this, "库端口必须在 1–65535。", "应用端口", MessageBoxButtons.OK, MessageBoxIcon.Warning);
            return;
        }

        var inst = SelectedOrCurrent();
        var runtimeRoot = inst?.RuntimeRoot ?? App.Settings.RuntimeRoot;
        if (string.IsNullOrWhiteSpace(runtimeRoot) || !Directory.Exists(runtimeRoot))
        {
            MessageBox.Show(this, "运行目录无效：" + runtimeRoot, "应用端口", MessageBoxButtons.OK, MessageBoxIcon.Warning);
            return;
        }

        testResult.Text = "正在检查旧/新端口占用（不卡界面）…";
        testResult.ForeColor = Theme.Wait;
        string host = hostBox.Text.Trim();
        string user = userBox.Text.Trim();
        string password = passwordBox.Text;

        _ = Task.Run(() =>
        {
            int oldPort = MysqlPortApply.ReadCurrentPort(runtimeRoot);
            bool oldMysqld = MysqlPortApply.IsMysqldListening(oldPort);
            bool newBusy = MysqlPortApply.IsPortListening(newPort);
            return (oldPort, oldMysqld, newBusy);
        }).ContinueWith(t =>
        {
            if (IsDisposed || !t.IsCompletedSuccessfully) return;
            void AskAndWrite()
            {
                var (oldPort, oldMysqld, newBusy) = t.Result;
                if (oldMysqld && oldPort != newPort)
                {
                    var ask = MessageBox.Show(this,
                        "旧端口 " + oldPort + " 仍有本区 mysqld 在听。\n\n" +
                        "换端口只会改配置，不会自动停旧库。建议先「结束占用并启动」停掉旧实例，或手动停库后再用新端口启动。\n\n" +
                        "仍要写入新端口 " + newPort + " 到 my.ini / lua / console.json 吗？",
                        "旧库仍在占用",
                        MessageBoxButtons.YesNo, MessageBoxIcon.Warning, MessageBoxDefaultButton.Button2);
                    if (ask != DialogResult.Yes)
                    {
                        testResult.Text = "已取消应用端口。";
                        testResult.ForeColor = Theme.Wait;
                        return;
                    }
                }
                if (newBusy && newPort != oldPort)
                {
                    var ask = MessageBox.Show(this,
                        "新端口 " + newPort + " 当前已被占用。写入配置后 start-db 可能仍失败。\n\n继续写入？",
                        "新端口被占用",
                        MessageBoxButtons.YesNo, MessageBoxIcon.Warning, MessageBoxDefaultButton.Button2);
                    if (ask != DialogResult.Yes)
                    {
                        testResult.Text = "已取消。可点「建议 " + MysqlPortApply.SuggestedAlternate + "」换空闲端口。";
                        testResult.ForeColor = Theme.Wait;
                        return;
                    }
                }

                testResult.Text = "正在写回 my.ini / lua / console.json…";
                testResult.ForeColor = Theme.Wait;
                _ = Task.Run(() => MysqlPortApply.ApplyToRuntime(runtimeRoot, newPort))
                    .ContinueWith(wt =>
                    {
                        if (IsDisposed || !wt.IsCompletedSuccessfully) return;
                        void Finish()
                        {
                            var result = wt.Result;
                            if (!result.Ok)
                            {
                                testResult.Text = "应用失败：" + result.Message;
                                testResult.ForeColor = Theme.Bad;
                                MessageBox.Show(this, result.Message, "应用端口失败", MessageBoxButtons.OK, MessageBoxIcon.Error);
                                return;
                            }

                            try
                            {
                                App.Settings.SetMysqlOverride(
                                    string.IsNullOrWhiteSpace(host) ? "127.0.0.1" : host,
                                    newPort, user, password);
                            }
                            catch (Exception ex)
                            {
                                AppendStartLog("console.json 写入失败：" + ex.Message);
                            }

                            lastConnectOk = null;
                            cachedPreflight = null;
                            portBox.Value = Math.Clamp(newPort, portBox.Minimum, portBox.Maximum);
                            AppendStartLog(result.Message.Replace("\r\n", "\n", StringComparison.Ordinal));
                            foreach (var c in result.Changes) AppendStartLog("  " + c);
                            App.AppendRun("已应用 MySQL 端口 " + oldPort + " → " + newPort + " @" + runtimeRoot);
                            testResult.Text = result.NewPortFree
                                ? "端口已改为 " + newPort + "（空闲）。请「启动对应数据库」再用「测试连接」。"
                                : "端口已改为 " + newPort + "。" + (result.OldPortStillListening
                                    ? "旧端口仍占用——先结束旧库，再启动新端口。"
                                    : "请启动/测连确认。");
                            testResult.ForeColor = Theme.Ready;
                            MessageBox.Show(this, result.Message, "应用端口到区服", MessageBoxButtons.OK, MessageBoxIcon.Information);
                            QueueBackgroundWork(App.Snapshot ?? new RuntimeSnapshot(), runConnectProbe: false);
                            App.RequestRefresh();
                        }
                        if (InvokeRequired) BeginInvoke(Finish);
                        else Finish();
                    }, TaskScheduler.Default);
            }
            if (InvokeRequired) BeginInvoke(AskAndWrite);
            else AskAndWrite();
        }, TaskScheduler.Default);
    }

    void RunTest(bool showFailureDialog = false)
    {
        EnsureFormCredentialsFromSelected();
        var selected = SelectedOrCurrent();
        var probe = selected != null
            ? new ConsoleSettings
            {
                RuntimeRoot = selected.RuntimeRoot,
                Python = App.Settings.Python,
                MysqlHost = App.Settings.MysqlHost,
                MysqlPort = App.Settings.MysqlPort,
                MysqlUser = App.Settings.MysqlUser,
                MysqlPassword = App.Settings.MysqlPassword,
            }
            : App.Settings;
        var file = DbConfig.LoadGameDb(probe);
        var cfg = CurrentFormConfig(file);
        if (string.IsNullOrWhiteSpace(cfg.Account) && !string.IsNullOrWhiteSpace(file.Account))
            cfg = cfg with { Account = file.Account };
        if (string.IsNullOrEmpty(cfg.Password) && !string.IsNullOrEmpty(file.Password))
            cfg = cfg with { Password = file.Password };
        if (string.IsNullOrWhiteSpace(cfg.Host))
            cfg = cfg with { Host = "127.0.0.1" };

        bool mysqlUpHint = selected?.Running == true || App.Snapshot?["mysql"]?.Alive == true;
        testResult.Text = "测连中（后台，不卡界面）…";
        testResult.ForeColor = Theme.Wait;
        var showDialog = showFailureDialog;
        int connectSeq = Interlocked.Increment(ref connectProbeSeq);

        _ = Task.Run(() =>
        {
            bool mysqlUp = mysqlUpHint;
            if (DbConfig.IsLoopback(cfg.Host))
            {
                try
                {
                    if (Native.TcpListeners().ContainsKey(cfg.Port))
                        mysqlUp = true;
                }
                catch { /* ignore */ }
            }
            var sw = Stopwatch.StartNew();
            var connectTask = Task.Run(() => DbConfig.TestConnection(probe, cfg, mysqlProcessRunning: mysqlUp));
            (bool Ok, string Message) result;
            if (connectTask.Wait(BackgroundTimeoutMs))
                result = connectTask.Result;
            else
                result = (false, "测连超时（" + BackgroundTimeoutMs + "ms）。MySQL 未监听时不会再卡死界面。");
            App.AppendRun("database-page RunTest " + sw.ElapsedMilliseconds + "ms ok=" + result.Ok);
            return (result, mysqlUp, connectSeq);
        }).ContinueWith(t =>
        {
            if (IsDisposed || !t.IsCompletedSuccessfully) return;
            var (result, mysqlUp, seqDone) = t.Result;
            void Apply()
            {
                if (seqDone != connectProbeSeq) return;
                lastConnectOk = result.Ok;
                testResult.Text = (result.Ok ? "成功：" : "失败：") + result.Message;
                testResult.ForeColor = result.Ok ? Theme.Ready : Theme.Bad;
                UpdateTipBar(mysqlUp: mysqlUp || result.Ok);
                UpdateStartButton();
                if (!result.Ok)
                {
                    AppendStartLog("测试连接失败：" + result.Message.Replace("\r\n", " | ", StringComparison.Ordinal).Replace("\n", " | ", StringComparison.Ordinal));
                    if (showDialog)
                        MessageBox.Show(this, result.Message + "\n\n若端口被占用但测连失败：请点「结束占用并启动」。\n若账号不对：先点「从区服配置重载」。",
                            "测试连接失败", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                }
                if (!result.Ok && !DbConfig.IsLoopback(cfg.Host))
                    AppendStartLog("测试 Host 非本机。若库是发布包自带实例，请改回 127.0.0.1。");
            }
            if (InvokeRequired) BeginInvoke(Apply);
            else Apply();
        }, TaskScheduler.Default);
    }

    static void Open(string path)
    {
        if (string.IsNullOrWhiteSpace(path) || (!File.Exists(path) && !Directory.Exists(path)))
        {
            MessageBox.Show("路径不存在：" + path, "打开", MessageBoxButtons.OK, MessageBoxIcon.Information);
            return;
        }
        Process.Start(new ProcessStartInfo { FileName = path, UseShellExecute = true });
    }
}

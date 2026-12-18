using System.Diagnostics;
using CqyhConsole.Core;

namespace CqyhConsole.Ui;

/// <summary>Startup chooser for runtime/release/python and the public WS/account endpoints.</summary>
public sealed class SetupForm : Form
{
    readonly ConsoleSettings settings;
    readonly TextBox runtimeBox;
    readonly TextBox releaseBox;
    readonly TextBox pythonBox;
    readonly TextBox ipBox;
    readonly NumericUpDown wsPort;
    readonly NumericUpDown accountPort;
    readonly NumericUpDown backendPort;
    readonly NumericUpDown nativePort;
    readonly TextBox mysqlHostBox;
    readonly NumericUpDown mysqlPortBox;
    readonly TextBox mysqlUserBox;
    readonly TextBox mysqlPasswordBox;
    readonly Label dbInfo;
    readonly Label dbCredentialHint;
    readonly Label dbReloadResult;
    readonly Label endpointHint;
    readonly bool allowCancel;

    public SetupForm(ConsoleSettings settings, bool allowCancel)
    {
        this.settings = settings;
        this.allowCancel = allowCancel;
        Text = "开区管理控制台 · 选择目录";
        Width = 860;
        Height = Math.Min(820, Screen.PrimaryScreen!.WorkingArea.Height - 40);
        MinimumSize = new Size(780, 600);
        StartPosition = FormStartPosition.CenterScreen;
        FormBorderStyle = FormBorderStyle.FixedDialog;
        MaximizeBox = false;
        MinimizeBox = false;
        BackColor = Theme.Paper;
        Font = Theme.Body;
        ControlBox = allowCancel;

        var root = new TableLayoutPanel
        {
            Dock = DockStyle.Fill,
            ColumnCount = 1,
            Padding = new Padding(18),
            AutoScroll = true,
        };
        root.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100));
        Controls.Add(root);

        void AddRow(Control c, bool fill = false)
        {
            root.RowStyles.Add(fill ? new RowStyle(SizeType.Percent, 100) : new RowStyle(SizeType.AutoSize));
            root.RowCount = root.RowStyles.Count;
            c.Dock = fill ? DockStyle.Fill : DockStyle.Top;
            root.Controls.Add(c);
        }

        AddRow(new Label
        {
            Text = "先选运行目录和 release 包目录。受保护目录会自动等于运行目录，不用手填。选好后会读取该目录下的数据库与入口配置。",
            AutoSize = true, ForeColor = Theme.Muted, MaximumSize = new Size(800, 0), Margin = new Padding(0, 0, 0, 12),
        });

        runtimeBox = PathRow(AddRow, "运行目录 runtimeRoot（含 ws_runtime.py）", settings.RuntimeRoot, BrowseRuntime);
        releaseBox = PathRow(AddRow, "release 根目录 releaseRoot（含 runtime / 清单，可后填）", settings.ReleaseRoot, BrowseRelease);
        pythonBox = PathRow(AddRow, "Python 绝对路径", settings.Python, BrowsePython);

        var findPy = Theme.Ghost("重新查找 Python");
        findPy.Click += (_, _) => DetectPython(promptIfMissing: true);
        var openPy = Theme.Ghost("打开 Python 下载页");
        openPy.Click += (_, _) => Process.Start(new ProcessStartInfo("https://www.python.org/downloads/windows/") { UseShellExecute = true });
        AddRow(ButtonRow(findPy, openPy));

        dbInfo = Theme.Warn("选择运行目录后，这里显示探测到的数据库位置。");
        AddRow(dbInfo);

        endpointHint = new Label
        {
            Text = "① 玩家入口 IP（须本机可绑定的网卡地址；七职业监听绑同一 IP。弹性公网/NAT 请先用网卡私网 IP，再做端口映射）",
            AutoSize = true, Font = Theme.Bold, ForeColor = Theme.Ink, Margin = new Padding(0, 8, 0, 6),
            MaximumSize = new Size(800, 0),
        };
        AddRow(endpointHint);

        var grid = new TableLayoutPanel { ColumnCount = 4, AutoSize = true, Dock = DockStyle.Top };
        grid.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute, 90));
        grid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 50));
        grid.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute, 100));
        grid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 50));
        ipBox = new TextBox { Dock = DockStyle.Fill, Font = Theme.Mono };
        wsPort = Num();
        accountPort = Num();
        backendPort = Num();
        nativePort = Num();
        grid.Controls.Add(new Label { Text = "入口 IP", AutoSize = true, Anchor = AnchorStyles.Left }, 0, 0);
        grid.Controls.Add(ipBox, 1, 0);
        grid.Controls.Add(new Label { Text = "WS 端口", AutoSize = true, Anchor = AnchorStyles.Left }, 2, 0);
        grid.Controls.Add(wsPort, 3, 0);
        grid.Controls.Add(new Label { Text = "账号端口", AutoSize = true, Anchor = AnchorStyles.Left }, 0, 1);
        grid.Controls.Add(accountPort, 1, 1);
        grid.Controls.Add(new Label { Text = "票据端口", AutoSize = true, Anchor = AnchorStyles.Left }, 2, 1);
        grid.Controls.Add(backendPort, 3, 1);
        grid.Controls.Add(new Label { Text = "原生端口", AutoSize = true, Anchor = AnchorStyles.Left }, 0, 2);
        grid.Controls.Add(nativePort, 1, 2);
        var suggest = Theme.Ghost("填网卡探测 IP");
        void RefreshEndpointHint()
        {
            var bindHint = EndpointConfig.BindabilityHint(ipBox.Text);
            endpointHint.Text = "① 玩家入口 IP：" + ipBox.Text.Trim() + "  WS " + wsPort.Value + "  账号 " + accountPort.Value +
                                "  · Gate监听 " + EndpointConfig.GateListenAddress(ipBox.Text);
            endpointHint.ForeColor = Theme.Ink;
        }
        suggest.Click += (_, _) =>
        {
            ipBox.Text = EndpointConfig.SuggestIp();
            RefreshEndpointHint();
        };
        ipBox.Leave += (_, _) => RefreshEndpointHint();
        grid.Controls.Add(suggest, 3, 2);
        AddRow(grid);
        AddRow(Theme.Hint("公网入口填写玩家能访问的公网IP；Gate自动监听本机0.0.0.0，避免弹性公网IP的10049绑定错误。账号服需支持公网回退；本机MySQL仍用127.0.0.1。"));

        AddRow(new Label
        {
            Text = "② 本机/远端 MySQL（写入 console.json，默认 127.0.0.1；测试前需先启服让 MySQL 起来）",
            AutoSize = true, Font = Theme.Bold, ForeColor = Theme.Ink, Margin = new Padding(0, 10, 0, 6),
            MaximumSize = new Size(800, 0),
        });
        AddRow(Theme.Hint("选好运行目录后会自动读区服配置。也可点「从区服配置重载」再填一次。进入控制台后，左侧「数据库」页同样有此按钮。"));
        var dbGrid = new TableLayoutPanel { ColumnCount = 4, AutoSize = true, Dock = DockStyle.Top };
        dbGrid.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute, 90));
        dbGrid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 50));
        dbGrid.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute, 100));
        dbGrid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 50));
        mysqlHostBox = new TextBox { Dock = DockStyle.Fill, Font = Theme.Mono, Text = "127.0.0.1" };
        mysqlPortBox = Num();
        mysqlPortBox.Value = 33360;
        mysqlUserBox = new TextBox { Dock = DockStyle.Fill, Font = Theme.Mono };
        mysqlPasswordBox = new TextBox { Dock = DockStyle.Fill, Font = Theme.Mono, UseSystemPasswordChar = true };
        dbGrid.Controls.Add(new Label { Text = "库 Host", AutoSize = true, Anchor = AnchorStyles.Left }, 0, 0);
        dbGrid.Controls.Add(mysqlHostBox, 1, 0);
        dbGrid.Controls.Add(new Label { Text = "库端口", AutoSize = true, Anchor = AnchorStyles.Left }, 2, 0);
        dbGrid.Controls.Add(mysqlPortBox, 3, 0);
        dbGrid.Controls.Add(new Label { Text = "库账号", AutoSize = true, Anchor = AnchorStyles.Left }, 0, 1);
        dbGrid.Controls.Add(mysqlUserBox, 1, 1);
        dbGrid.Controls.Add(new Label { Text = "库密码", AutoSize = true, Anchor = AnchorStyles.Left }, 2, 1);
        dbGrid.Controls.Add(mysqlPasswordBox, 3, 1);
        AddRow(dbGrid);

        var reloadDb = Theme.Ok("从区服配置重载");
        reloadDb.Click += (_, _) => ReloadMysqlFromAreaConfig();
        AddRow(ButtonRow(reloadDb));
        dbCredentialHint = Theme.Hint(DbConfig.CredentialSourceHint(settings));
        dbCredentialHint.MaximumSize = new Size(800, 0);
        AddRow(dbCredentialHint);
        dbReloadResult = new Label
        {
            AutoSize = true, ForeColor = Theme.Ink, Margin = new Padding(0, 2, 0, 4),
            MaximumSize = new Size(800, 0),
        };
        AddRow(dbReloadResult);

        AddRow(Theme.Hint("保存后：公网公告入口写入layout和账号配置；Gate的ListenAddress独立使用本机监听地址。MySQL覆盖保存在console.json，区服Lua默认不改。"));

        var ok = Theme.Ok("保存并进入控制台");
        var cancel = Theme.Ghost(allowCancel ? "取消" : "退出");
        ok.Click += (_, _) => AcceptSetup();
        cancel.Click += (_, _) =>
        {
            DialogResult = allowCancel ? DialogResult.Cancel : DialogResult.Abort;
            Close();
        };
        AcceptButton = ok;
        CancelButton = cancel;
        var footer = new Panel { Dock = DockStyle.Bottom, Height = 60, Padding = new Padding(18, 6, 18, 6), BackColor = Theme.Paper };
        footer.Controls.Add(ButtonRow(ok, cancel));
        Controls.Add(footer);

        runtimeBox.Leave += (_, _) => RefreshDerived();
        Load += (_, _) =>
        {
            if (string.IsNullOrWhiteSpace(pythonBox.Text))
                DetectPython(promptIfMissing: false);
            RefreshDerived();
        };
    }

    TextBox PathRow(Action<Control, bool> add, string label, string value, EventHandler browse)
    {
        add(new Label { Text = label, AutoSize = true, ForeColor = Theme.Muted, Margin = new Padding(0, 6, 0, 2) }, false);
        var box = new TextBox { Text = value, Font = Theme.Mono, Width = 700 };
        var btn = Theme.Ghost("浏览…");
        btn.Click += browse;
        var row = new FlowLayoutPanel { AutoSize = true, WrapContents = false };
        row.Controls.Add(box);
        row.Controls.Add(btn);
        add(row, false);
        return box;
    }

    static NumericUpDown Num() => new()
    {
        Minimum = 1, Maximum = 65535, Width = 100, Font = Theme.Mono,
        ThousandsSeparator = false,
    };

    static FlowLayoutPanel ButtonRow(params Control[] buttons)
    {
        var row = new FlowLayoutPanel { AutoSize = true, WrapContents = true, Margin = new Padding(0, 8, 0, 4) };
        row.Controls.AddRange(buttons);
        return row;
    }

    void BrowseRuntime(object? sender, EventArgs e)
    {
        using var dlg = new FolderBrowserDialog { Description = "选择 WS 运行目录（含 ws_runtime.py）", UseDescriptionForTitle = true };
        if (Directory.Exists(runtimeBox.Text)) dlg.SelectedPath = runtimeBox.Text;
        if (dlg.ShowDialog(this) != DialogResult.OK) return;
        runtimeBox.Text = dlg.SelectedPath;
        // Convenience: if user picked a release root, also fill release and use its runtime.
        if (File.Exists(Path.Combine(dlg.SelectedPath, "package-manifest.private.json")) &&
            Directory.Exists(Path.Combine(dlg.SelectedPath, "runtime")))
        {
            releaseBox.Text = dlg.SelectedPath;
            runtimeBox.Text = Path.Combine(dlg.SelectedPath, "runtime");
        }
        else if (File.Exists(Path.Combine(dlg.SelectedPath, "ws_runtime.py")) &&
                 Directory.GetParent(dlg.SelectedPath) is { } parent &&
                 File.Exists(Path.Combine(parent.FullName, "package-manifest.private.json")))
        {
            releaseBox.Text = parent.FullName;
        }
        RefreshDerived();
    }

    void BrowseRelease(object? sender, EventArgs e)
    {
        using var dlg = new FolderBrowserDialog { Description = "选择 release 根目录", UseDescriptionForTitle = true };
        if (Directory.Exists(releaseBox.Text)) dlg.SelectedPath = releaseBox.Text;
        if (dlg.ShowDialog(this) != DialogResult.OK) return;
        releaseBox.Text = dlg.SelectedPath;
        if (string.IsNullOrWhiteSpace(runtimeBox.Text) && Directory.Exists(Path.Combine(dlg.SelectedPath, "runtime")))
            runtimeBox.Text = Path.Combine(dlg.SelectedPath, "runtime");
        RefreshDerived();
    }

    void BrowsePython(object? sender, EventArgs e)
    {
        using var dlg = new OpenFileDialog
        {
            Title = "选择 python.exe",
            Filter = "python.exe|python.exe|可执行文件|*.exe",
            FileName = "python.exe",
        };
        if (File.Exists(pythonBox.Text)) dlg.InitialDirectory = Path.GetDirectoryName(pythonBox.Text);
        if (dlg.ShowDialog(this) == DialogResult.OK)
            pythonBox.Text = dlg.FileName;
    }

    void DetectPython(bool promptIfMissing)
    {
        var found = PythonFinder.Find();
        if (found != null)
        {
            pythonBox.Text = found;
            return;
        }
        if (promptIfMissing)
        {
            MessageBox.Show(this,
                "这台机器上没有找到可用的 Python。\n\n请安装 Python 3.11 或更高版本（勾选 Add python.exe to PATH），安装后再点「重新查找 Python」。\n也可点「浏览…」手动选 python.exe。",
                "需要安装 Python", MessageBoxButtons.OK, MessageBoxIcon.Warning);
        }
    }

    void RefreshDerived()
    {
        var probe = new ConsoleSettings
        {
            RuntimeRoot = runtimeBox.Text.Trim(),
            ReleaseRoot = releaseBox.Text.Trim(),
            Python = pythonBox.Text.Trim(),
        };
        dbCredentialHint.Text = DbConfig.CredentialSourceHint(probe);
        if (!Directory.Exists(probe.RuntimeRoot) || !File.Exists(Path.Combine(probe.RuntimeRoot, "ws_runtime.py")))
        {
            dbInfo.Text = "运行目录无效：需要存在 ws_runtime.py。";
            return;
        }
        var ini = DbConfig.LoadMysqlIni(probe);
        var db = DbConfig.LoadGameDb(probe);
        probe.MysqlHost = settings.MysqlHost;
        probe.MysqlPort = settings.MysqlPort;
        probe.MysqlUser = settings.MysqlUser;
        probe.MysqlPassword = settings.MysqlPassword;
        var eff = DbConfig.Effective(probe);
        dbInfo.Text =
            "已同步数据库探测（本机库默认 127.0.0.1，与公网入口无关）：\n" +
            "角色库 " + (db.RoleDb.Length == 0 ? "—" : db.RoleDb) +
            " / 日志库 " + (db.LogDb.Length == 0 ? "—" : db.LogDb) +
            " @ " + eff.Host + ":" + eff.Port + " 账号 " + (string.IsNullOrEmpty(eff.Account) ? "—" : eff.Account) + "\n" +
            "datadir " + (ini?.DataDir ?? "—") + "\n" +
            "basedir " + (ini?.BaseDir ?? "—") + "\n" +
            "配置 " + (string.IsNullOrEmpty(db.SourceFile) ? "—" : db.SourceFile);
        mysqlHostBox.Text = string.IsNullOrWhiteSpace(eff.Host) ? "127.0.0.1" : eff.Host;
        mysqlPortBox.Value = Clamp(eff.Port);
        mysqlUserBox.Text = eff.Account;
        mysqlPasswordBox.Text = eff.Password;

        var ep = EndpointConfig.Load(probe);
        ipBox.Text = string.IsNullOrWhiteSpace(ep.PublicIp) ? EndpointConfig.SuggestIp() : ep.PublicIp;
        wsPort.Value = Clamp(ep.WsPort);
        accountPort.Value = Clamp(ep.AccountPort);
        backendPort.Value = Clamp(ep.BackendPort);
        nativePort.Value = Clamp(ep.NativePort);
        var bindHint = EndpointConfig.BindabilityHint(ipBox.Text);
        endpointHint.Text = "① 玩家入口 IP：" + ipBox.Text + "  WS " + wsPort.Value + "  账号 " + accountPort.Value +
                            "  · Gate监听 " + EndpointConfig.GateListenAddress(ipBox.Text);
        endpointHint.ForeColor = Theme.Ink;
    }

    void ReloadMysqlFromAreaConfig()
    {
        var probe = new ConsoleSettings
        {
            RuntimeRoot = runtimeBox.Text.Trim(),
            ReleaseRoot = releaseBox.Text.Trim(),
            Python = pythonBox.Text.Trim(),
        };
        dbCredentialHint.Text = DbConfig.CredentialSourceHint(probe);
        if (!Directory.Exists(probe.RuntimeRoot) || !File.Exists(Path.Combine(probe.RuntimeRoot, "ws_runtime.py")))
        {
            dbReloadResult.Text = "运行目录无效，无法重载。请先选含 ws_runtime.py 的 runtime。";
            dbReloadResult.ForeColor = Theme.Bad;
            return;
        }

        var file = DbConfig.LoadGameDb(probe);
        mysqlHostBox.Text = string.IsNullOrWhiteSpace(file.Host) ? "127.0.0.1" : file.Host;
        mysqlPortBox.Value = Clamp(file.Port <= 0 ? 33360 : file.Port);
        mysqlUserBox.Text = file.Account;
        mysqlPasswordBox.Text = file.Password;

        var msg = DbConfig.DescribeReload(file);
        if (!DbConfig.IsLoopback(mysqlHostBox.Text.Trim()))
        {
            msg += "\n提示：Host 不是 127.0.0.1。本机发布包库通常应填 127.0.0.1（未自动改写区服 lua）。";
            dbReloadResult.ForeColor = Theme.Wait;
        }
        else
            dbReloadResult.ForeColor = Theme.Ready;
        dbReloadResult.Text = msg;
    }

    static decimal Clamp(int v) => Math.Clamp(v <= 0 ? 1 : v, 1, 65535);

    void AcceptSetup()
    {
        try
        {
            if (!PythonFinder.IsUsable(pythonBox.Text.Trim()))
            {
                DetectPython(promptIfMissing: true);
                if (!PythonFinder.IsUsable(pythonBox.Text.Trim()))
                    return;
            }

            var bindHint = EndpointConfig.BindabilityHint(ipBox.Text);
            if (bindHint != null && !AccountServerFallback.SupportsAnyFallback(runtimeBox.Text.Trim()))
            {
                var choice = MessageBox.Show(this,
                    bindHint + "\n\n仍要保存这个入口 IP 吗？若账号服尚无 0.0.0.0 回退，保存后可一键部署新账号服再启服。",
                    "入口 IP 可能无法绑定",
                    MessageBoxButtons.YesNo, MessageBoxIcon.Warning, MessageBoxDefaultButton.Button2);
                if (choice != DialogResult.Yes) return;
            }

            settings.ApplyRoots(runtimeBox.Text.Trim(), releaseBox.Text.Trim(), pythonBox.Text.Trim());
            settings.SetMysqlOverride(mysqlHostBox.Text, (int)mysqlPortBox.Value, mysqlUserBox.Text, mysqlPasswordBox.Text);
            var snap = new EndpointSnapshot
            {
                PublicIp = ipBox.Text.Trim(),
                WsPort = (int)wsPort.Value,
                AccountPort = (int)accountPort.Value,
                BackendPort = (int)backendPort.Value,
                NativePort = (int)nativePort.Value,
                NativeIp = "127.0.0.1",
            };
            EndpointConfig.Apply(settings, snap);

            if (bindHint != null && !AccountServerFallback.SupportsAnyFallback(settings.RuntimeRoot))
            {
                var deployChoice = MessageBox.Show(this,
                    AccountServerFallback.DeployPromptBody(settings.RuntimeRoot, snap.PublicIp),
                    AccountServerFallback.DeployPromptTitle,
                    MessageBoxButtons.YesNo, MessageBoxIcon.Warning, MessageBoxDefaultButton.Button1);
                if (deployChoice == DialogResult.Yes)
                {
                    var (ok, message) = AccountServerFallback.DeployToRuntime(settings);
                    MessageBox.Show(this, message, ok ? "账号服已更新" : "部署失败",
                        MessageBoxButtons.OK, ok ? MessageBoxIcon.Information : MessageBoxIcon.Error);
                    if (!ok) return;
                }
            }
            // ApplyRoots already aligns my.ini; surface the result in the probe label.
            var ini = DbConfig.LoadMysqlIni(settings);
            var tips = MysqlIniFix.DiagnosePaths(settings.RuntimeRoot);
            dbInfo.Text = (tips.Count == 0
                               ? "已自动对齐 my.ini 到当前区服目录。\n"
                               : "my.ini 仍有问题：\n- " + string.Join("\n- ", tips.Take(2)) + "\n") +
                           "basedir " + (ini?.BaseDir ?? "—") + "\n" +
                           "datadir " + (ini?.DataDir ?? "—");
            DialogResult = DialogResult.OK;
            Close();
        }
        catch (Exception ex)
        {
            MessageBox.Show(this, ex.Message, "无法保存", MessageBoxButtons.OK, MessageBoxIcon.Error);
        }
    }
}

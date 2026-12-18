using CqyhConsole.Core;
using CqyhConsole.Ui.Pages;

namespace CqyhConsole.Ui;

public sealed class MainForm : Form
{
    static readonly (string Key, string Text, string Group, bool Ready)[] Nav =
    {
        ("cert", "CertServer", "host", true),
        ("power", "开关", "run", true), ("board", "运行窗口", "run", true), ("ports", "端口", "run", true),
        ("deploy", "部署校验", "run", true), ("dbase", "数据库", "run", true), ("wipe", "清档开区", "run", true),
        ("drops", "怪物爆率", "game", true), ("npc", "刷怪/NPC", "game", true), ("shop", "商店物品", "game", true), ("gmm", "珍宝商城", "game", true), ("notice", "临时公告", "game", true),
        ("roles", "角色查询", "acc", true), ("ban", "封禁列表", "acc", true), ("gm", "命令/GM", "acc", true),
    };

    readonly ConsoleApp app;
    readonly Panel banner;
    readonly Label bannerK, bannerName, bannerSub, bannerRK, bannerEntry, bannerRSub;
    readonly Label topStatus;
    readonly Label topPaths;
    readonly Label endpointBar;
    readonly ZoneItem zoneItem;
    readonly FlowLayoutPanel zoneList;
    readonly FlowLayoutPanel nav;
    readonly Panel content;
    readonly Dictionary<string, NavButton> navButtons = new();
    readonly Dictionary<string, PageBase> pages = new();
    readonly System.Windows.Forms.Timer timer;
    string view = "power";
    bool refreshing, refreshAgain;

    public MainForm(ConsoleApp app)
    {
        this.app = app;
        Text = "开区管理控制台";
        var workArea = Screen.PrimaryScreen!.WorkingArea;
        Size = new Size(Math.Min(1360, workArea.Width - 32), Math.Min(860, workArea.Height - 40));
        MinimumSize = new Size(1024, 640);
        StartPosition = FormStartPosition.CenterScreen;
        BackColor = Theme.Back;
        Font = Theme.Body;

        var top = new Panel { Dock = DockStyle.Top, Height = 46, BackColor = Theme.Side };
        top.Controls.Add(new Label { Text = "开区管理", Font = new Font("Microsoft YaHei UI", 11.5f, FontStyle.Bold), ForeColor = Theme.SideText, AutoSize = true, Location = new Point(16, 12) });
        topPaths = new Label
        {
            Text = PathSummary(),
            ForeColor = Color.FromArgb(0xb7, 0xae, 0xa2), AutoSize = false, AutoEllipsis = true, Location = new Point(110, 15),
            Size = new Size(500, 22),
        };
        top.Controls.Add(topPaths);
        topStatus = new Label { ForeColor = Color.FromArgb(0xb7, 0xae, 0xa2), AutoSize = true, Anchor = AnchorStyles.Top | AnchorStyles.Right };
        var setup = Theme.Button("目录与入口", Theme.Side, Theme.SideText, Color.FromArgb(0x5c, 0x53, 0x4b));
        setup.Anchor = AnchorStyles.Top | AnchorStyles.Right;
        setup.Click += (_, _) => OpenSetup();
        var refresh = Theme.Button("立即刷新", Theme.Side, Theme.SideText, Color.FromArgb(0x5c, 0x53, 0x4b));
        refresh.Anchor = AnchorStyles.Top | AnchorStyles.Right;
        refresh.Click += (_, _) => RefreshNow();
        top.Controls.Add(topStatus);
        top.Controls.Add(setup);
        top.Controls.Add(refresh);
        top.Resize += (_, _) =>
        {
            refresh.Location = new Point(top.Width - refresh.Width - 16, (top.Height - refresh.Height) / 2);
            setup.Location = new Point(refresh.Left - setup.Width - 8, refresh.Top);
            topStatus.Location = new Point(setup.Left - topStatus.Width - 12, 15);
            topPaths.Width = Math.Max(80, topStatus.Left - topPaths.Left - 12);
        };

        endpointBar = new Label
        {
            Dock = DockStyle.Top,
            Height = 34,
            TextAlign = ContentAlignment.MiddleLeft,
            Padding = new Padding(18, 0, 18, 0),
            BackColor = Theme.WarnBack,
            ForeColor = Theme.WarnText,
            Font = Theme.Bold,
            Cursor = Cursors.Hand,
            Text = "当前入口：读取中…（点击可修改 IP/端口）",
        };
        endpointBar.Click += (_, _) => OpenSetup();

        banner = new Panel { Dock = DockStyle.Top, Height = 78, BackColor = Theme.Stop, Padding = new Padding(18, 8, 18, 8) };
        bannerK = BannerLabel(Theme.Small, new Point(18, 8));
        bannerName = BannerLabel(Theme.BannerName, new Point(15, 22));
        bannerSub = BannerLabel(Theme.Small, new Point(18, 56));
        bannerRK = BannerLabel(Theme.Small, Point.Empty);
        bannerEntry = BannerLabel(Theme.BannerEntry, Point.Empty);
        bannerRSub = BannerLabel(Theme.Small, Point.Empty);
        foreach (var l in new[] { bannerRK, bannerEntry, bannerRSub }) l.TextChanged += (_, _) => LayoutBannerRight();
        banner.Resize += (_, _) => LayoutBannerRight();

        var aside = new Panel { Dock = DockStyle.Left, Width = 248, BackColor = Theme.Side2, Padding = new Padding(8, 0, 8, 8) };
        zoneItem = new ZoneItem { Dock = DockStyle.Top };
        var sideHead = new Panel { Dock = DockStyle.Top, Height = 40 };
        sideHead.Controls.Add(new Label { Text = "分区", Font = Theme.Bold, ForeColor = Theme.SideText, AutoSize = true, Location = new Point(4, 12) });
        var addZone = Theme.Button("新建", Theme.Side2, Color.FromArgb(0x8d, 0x86, 0x7e), Color.FromArgb(0x5a, 0x52, 0x4a));
        addZone.Enabled = true;
        addZone.Location = new Point(180, 8);
        new ToolTip().SetToolTip(addZone, "复制当前玩法配置并初始化一个独立的空服新区");
        addZone.Click += (_, _) => CreateZone();
        sideHead.Controls.Add(addZone);
        aside.Controls.Add(zoneItem);
        aside.Controls.Add(sideHead);
        zoneList = new FlowLayoutPanel { Dock = DockStyle.Fill, FlowDirection = FlowDirection.TopDown, WrapContents = false, AutoScroll = true, Padding = new Padding(0, 8, 0, 0) };
        aside.Controls.Add(zoneList);
        zoneList.BringToFront();
        RefreshZones();

        var main = new Panel { Dock = DockStyle.Fill, BackColor = Theme.Paper };
        nav = new FlowLayoutPanel { Dock = DockStyle.Top, Height = 42, BackColor = Theme.NavBack, Padding = new Padding(12, 8, 12, 6), WrapContents = true, AutoSize = true, AutoSizeMode = AutoSizeMode.GrowAndShrink };
        var tips = new ToolTip();
        string? prev = null;
        foreach (var (key, text, group, ready) in Nav)
        {
            if (prev != null && prev != group)
                nav.Controls.Add(new Panel { Width = 1, Height = 16, BackColor = Color.FromArgb(0xcf, 0xc6, 0xb6), Margin = new Padding(4, 5, 10, 0) });
            prev = group;
            var b = new NavButton(text, key is "power" or "deploy") { Enabled = ready };
            if (!ready) tips.SetToolTip(b, key == "gm" ? "本次按要求不开发 GM 功能" : "后续版本开放");
            b.Click += (_, _) => Show(key);
            navButtons[key] = b;
            nav.Controls.Add(b);
        }
        nav.MinimumSize = new Size(0, 42);
        main.Resize += (_, _) => { nav.MaximumSize = new Size(main.ClientSize.Width, 0); nav.PerformLayout(); };
        var navLine = new Panel { Dock = DockStyle.Top, Height = 1, BackColor = Theme.Line };
        content = new Panel { Dock = DockStyle.Fill, BackColor = Theme.Paper };
        main.Controls.Add(content);
        main.Controls.Add(navLine);
        main.Controls.Add(nav);

        Controls.Add(main);
        Controls.Add(aside);
        Controls.Add(banner);
        Controls.Add(endpointBar);
        Controls.Add(top);

        app.RefreshRequested += () => { if (IsHandleCreated) BeginInvoke(RefreshNow); };
        app.RunLogAppended += _ => { if (IsHandleCreated) BeginInvoke(UpdateTop); };

        timer = new System.Windows.Forms.Timer { Interval = app.Settings.RefreshSeconds * 1000 };
        timer.Tick += (_, _) => RefreshNow();
        Shown += (_, _) => { Show(view); RefreshNow(); timer.Start(); };
        FormClosing += OnClosing;
    }

    Label BannerLabel(Font font, Point at)
    {
        var l = new Label { Font = font, ForeColor = Color.FromArgb(0xff, 0xf8, 0xee), AutoSize = true, Location = at, BackColor = Color.Transparent };
        banner.Controls.Add(l);
        return l;
    }

    void LayoutBannerRight()
    {
        int right = banner.Width - 18;
        bannerRK.Location = new Point(right - bannerRK.Width, 8);
        bannerEntry.Location = new Point(right - bannerEntry.Width, 24);
        bannerRSub.Location = new Point(right - bannerRSub.Width, 54);
    }

    public void ShowPage(string key) => Show(key);

    void RefreshZones()
    {
        zoneList.Controls.Clear();
        foreach (var zone in ZoneCatalog.Load(app.Settings))
        {
            var card=new Panel{Width=224,Height=84,BackColor=Theme.Side};
            var title=new Button{Text=zone.Name,Location=new Point(4,4),Size=new Size(216,30),FlatStyle=FlatStyle.Flat,ForeColor=Theme.SideText};
            title.Click+=(_,_)=>SwitchZone(zone.Runtime);
            var diag=Theme.Ghost("环境和配置诊断");diag.Location=new Point(8,42);
            diag.Click+=(_,_)=>{
                var cfg=new ConsoleSettings{RuntimeRoot=zone.Runtime,ReleaseRoot=Path.GetDirectoryName(zone.Runtime)??"",Python=app.Settings.Python};
                new DiagnosisForm(app,cfg).ShowDialog(this);
            };
            card.Controls.Add(title);card.Controls.Add(diag);zoneList.Controls.Add(card);
        }
    }
    void SwitchZone(string runtime)
    {
        if(app.Runner.Busy){MessageBox.Show(this,"启停操作进行中，完成后再切换分区。");return;}
        if(!Directory.Exists(runtime)||!File.Exists(Path.Combine(runtime,"ws_runtime.py"))){MessageBox.Show(this,"该分区目录不存在或缺少ws_runtime.py，请在目录与入口中重新指定：\n"+runtime);return;}
        foreach(var page in pages.Values)page.Dispose();pages.Clear();content.Controls.Clear();
        app.Settings.MysqlHost="";app.Settings.MysqlPort=0;app.Settings.MysqlUser="";app.Settings.MysqlPassword="";
        app.Settings.ReleaseRoot=Path.GetDirectoryName(runtime)??"";
        app.RetargetRuntime(runtime);RefreshZones();Show("power");
    }
    void CreateZone()
    {
        if(app.Runner.Busy){MessageBox.Show(this,"请等待启停操作结束。");return;}
        using var form=new NewZoneForm(app);
        if(form.ShowDialog(this)==DialogResult.OK&&form.CreatedRuntime is {} root)
        {
            var namefile=Path.Combine(Path.GetDirectoryName(root)!,"zone-name.txt");
            ZoneCatalog.Add(app.Settings,File.Exists(namefile)?File.ReadAllText(namefile):Path.GetFileName(Path.GetDirectoryName(root))??"新区",root);
            SwitchZone(root);
        }
    }

    void Show(string key)
    {
        view = key;
        foreach (var (k, b) in navButtons) b.Selected = k == key;
        if (!pages.TryGetValue(key, out var page))
        {
            page = key switch
            {
                "cert" => new CertPage(app),
                "board" => new BoardPage(app),
                "ports" => new PortsPage(app),
                "deploy" => new DeployPage(app),
                "dbase" => new DatabasePage(app),
                "wipe" => new WipePage(app),
                "drops" => new DropsPage(app),
                "npc" => new SceneSpawnsPage(app),
                "gmm" => new GmmPage(app),
                "shop" => new ShopEditorPage(app, false),
                "gm" => new GmPage(app),
                "notice" => new NoticePage(app),
                "roles" => new RolesPage(app),
                "ban" => new BanPage(app),
                _ => new PowerPage(app),
            };
            pages[key] = page;
        }
        content.SuspendLayout();
        content.Controls.Clear();
        content.Controls.Add(page);
        content.ResumeLayout();
        if (app.Snapshot != null) Apply(app.Snapshot);
    }

    async void RefreshNow()
    {
        if (refreshing) { refreshAgain = true; return; }
        refreshing = true;
        try
        {
            do
            {
                refreshAgain = false;
                bool busy = app.Runner.Busy;
                var snapshot = await Task.Run(() => RuntimeStatus.Take(app.Settings, busy));
                if (IsDisposed) return;
                app.SetSnapshot(snapshot);
                Apply(snapshot);
            } while (refreshAgain);
        }
        finally { refreshing = false; }
    }

    void Apply(RuntimeSnapshot s)
    {
        bool cert = view == "cert";
        if (cert)
        {
            var c = s["certserver"];
            banner.BackColor = Theme.Shared;
            bannerK.Text = "本机共用服务";
            bannerName.Text = "CertServer";
            bannerSub.Text = "全机一份，不随分区复制。各区 Game、Manage 启动时来取一次数学表，取完即断开。";
            bannerRK.Text = "监听";
            bannerEntry.Text = "127.0.0.1:8111";
            bannerRSub.Text = (c?.Alive == true ? "正在监听 · PID " + c.Pid : "未启动 · PID —");
        }
        else
        {
            banner.BackColor = Theme.PhaseColor(s.Phase);
            bannerK.Text = "当前区服";
            bannerName.Text = s.AreaName;
            bannerSub.Text = "Area " + s.AreaId + " · " + (app.Runner.Busy ? "正在执行开关" : s.PhaseDetail) + " · 目录 " + app.Settings.RuntimeRoot;
            bannerRK.Text = "玩家入口（WS）";
            bannerEntry.Text = s.Layout?.WsEndpoint ?? "—";
            var mysql = s["mysql"];
            var account = s["account"];
            bannerRSub.Text = "账号服 " + (account?.Alive == true ? "运行中" : "未运行") + " · MySQL " + (mysql?.Alive == true ? "运行中" : "未运行");
        }
        LayoutBannerRight();

        zoneItem.ZoneName = s.AreaName;
        zoneItem.Phase = s.Phase;
        zoneItem.Detail = "Area " + s.AreaId + " · " + Theme.PhaseText(s.Phase);
        zoneItem.Invalidate();

        if (pages.TryGetValue(view, out var page)) page.Bind(s);
        UpdateTop();
        UpdateEndpointBar(s);
        topPaths.Text = PathSummary();
        if (s.Error != null) topStatus.Text = "读取状态失败：" + s.Error;
    }

    string PathSummary() =>
        "运行目录 " + app.Settings.RuntimeRoot +
        (string.IsNullOrWhiteSpace(app.Settings.ReleaseRoot) ? "" : "  ·  release " + app.Settings.ReleaseRoot);

    void UpdateEndpointBar(RuntimeSnapshot s)
    {
        var ep = EndpointConfig.Load(app.Settings);
        var db = DbConfig.Effective(app.Settings);
        var mysql = s["mysql"];
        var syncHint = EndpointConfig.EndpointSyncHint(app.Settings);
        var needsConfig = syncHint != null;
        endpointBar.BackColor = needsConfig ? Color.FromArgb(0xff, 0xeb, 0xeb) : Theme.WarnBack;
        endpointBar.ForeColor = needsConfig ? Theme.Bad : Theme.WarnText;
        var baseLine = "玩家入口(公网) " + ep.PublicIp + ":" + ep.WsPort +
                       "  · 账号口 " + ep.AccountPort +
                       "  · MySQL(本机常用127.0.0.1) " + db.Host + ":" + db.Port +
                       " / " + (string.IsNullOrEmpty(db.RoleDb) ? "—" : db.RoleDb) +
                       (mysql?.Alive == true ? " · MySQL运行中" : " · MySQL未运行→先开关启服");
        endpointBar.Text = needsConfig
            ? "当前 IP/入口需要配置：" + TruncateSyncHint(syncHint!) + "  · 点击「目录与入口」保存并同步三联文件"
            : baseLine + "  · 点击可改";
        if (s.Layout?.WsEndpoint is { Length: > 0 } ws)
            bannerEntry.Text = view == "cert" ? bannerEntry.Text : ws;
    }

    static string TruncateSyncHint(string hint) =>
        hint.Length <= 160 ? hint : hint[..157] + "…";

    public void OpenSetup()
    {
        if (app.Runner.Busy)
        {
            MessageBox.Show(this, "启停进行中，不能切换目录或入口。", "目录与入口", MessageBoxButtons.OK, MessageBoxIcon.Warning);
            return;
        }
        using var setup = new SetupForm(app.Settings, allowCancel: true);
        if (setup.ShowDialog(this) != DialogResult.OK) return;
        pages.Clear();
        content.Controls.Clear();
        Show(view);
        app.AppendRun("已更新目录/入口：" + app.Settings.RuntimeRoot);
          RefreshZones();
        var aligned = MysqlIniFix.AlignRuntimePaths(app.Settings.RuntimeRoot);
        if (aligned != null)
            app.AppendRun(aligned.Replace("\r\n", " | ", StringComparison.Ordinal).Replace("\n", " | ", StringComparison.Ordinal));
        RefreshNow();
    }

    void UpdateTop()
    {
        var s = app.Snapshot;
        topStatus.Text = (app.Runner.Busy ? "正在执行 " + (app.Runner.Current == LifecycleAction.Start ? "启动" : "停止") + " · " : "") +
                         (s != null ? "状态更新于 " + s.Taken.ToString("HH:mm:ss") : "正在读取状态");
        topStatus.Parent?.PerformLayout();
        if (topStatus.Parent is Control top)
        {
            var buttons = top.Controls.OfType<Button>().OrderBy(b => b.Left).ToList();
            if (buttons.Count > 0)
                topStatus.Location = new Point(buttons[0].Left - topStatus.Width - 12, 15);
        }
    }

    /// <summary>Self-check: draws every ready page off-screen to PNG files, then closes. Never touches lifecycle.</summary>
    public void RenderPagesOnShown(string dir)
    {
        StartPosition = FormStartPosition.Manual;
        Location = new Point(-4000, -4000);
        ShowInTaskbar = false;
        Shown += async (_, _) =>
        {
            Directory.CreateDirectory(dir);
            while (app.Snapshot == null) await Task.Delay(100);
            foreach (var (key, _, _, ready) in Nav)
            {
                if (!ready) continue;
                Show(key);
                await Task.Delay(300);
                using var bmp = new Bitmap(Width, Height);
                DrawToBitmap(bmp, new Rectangle(0, 0, Width, Height));
                bmp.Save(Path.Combine(dir, key + ".png"), System.Drawing.Imaging.ImageFormat.Png);
            }
            Close();
        };
    }

    void OnClosing(object? sender, FormClosingEventArgs e)
    {
        if (!app.Runner.Busy) return;
        MessageBox.Show(this, "启动或停止还在进行。现在关闭会打断 ws_runtime.py，可能让服务端停在半路或丢存档。\n\n等日志里出现「完成」或「失败」后再关闭。",
            "不能关闭", MessageBoxButtons.OK, MessageBoxIcon.Warning);
        e.Cancel = true;
    }
}

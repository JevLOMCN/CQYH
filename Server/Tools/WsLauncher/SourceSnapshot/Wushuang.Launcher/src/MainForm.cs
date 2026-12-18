using System.ComponentModel;
using System.Diagnostics;
using System.Drawing.Drawing2D;
using System.Net.Sockets;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using Wushuang.Launcher.Core;

namespace Wushuang.Launcher;

public sealed class MainForm : Form
{
    private sealed class RunningGame(Process process, AccountSession session)
    {
        public Process Process { get; } = process;
        public AccountSession Session { get; } = session;
        public CancellationTokenSource Lifetime { get; } = new();
        public Task MonitorTask { get; set; } = Task.CompletedTask;
    }

    private readonly LauncherSettings _settings;
    private readonly string _configPath;
    private readonly string _installationDirectory;
    private readonly HttpClient _http = new() { Timeout = TimeSpan.FromSeconds(20) };
    private readonly HttpClient _updateHttp = new() { Timeout = Timeout.InfiniteTimeSpan };
    private readonly List<RunningGame> _games = [];
    private readonly StringBuilder _log = new();
    private readonly Dictionary<string, ServerStatusResult> _online = new(StringComparer.OrdinalIgnoreCase);
    private readonly CancellationTokenSource _probeCts = new();

    private CancellationTokenSource? _busyCts;
    private CancellationTokenSource? _contentCts;
    private bool _closing;
    private bool _probeBusy;
    private bool _updateReady;
    private bool _updating;
    private ServerListResult? _list;
    private ClientUpdatePlan? _plan;
    private string _newsTab = "活动";
    private System.Windows.Forms.Timer? _probeTimer;

    private SkinCard _loginCard = null!;
    private TextBox _accountBox = null!;
    private TextBox _passwordBox = null!;
    private ComboBox _serverBox = null!;
    private SkinButton _startButton = null!;
    private SkinButton _cancelButton = null!;
    private SkinButton _updateButton = null!;
    private SkinButton _refreshButton = null!;
    private SkinButton _registerButton = null!;
    private SkinButton _settingsButton = null!;
    private Label _titleLabel = null!;
    private Label _statusLabel = null!;
    private SkinProgressBar _progress = null!;
    private Label _percentLabel = null!;
    private Label _bytesLabel = null!;
    private Label _speedLabel = null!;
    private ContentView _focusContent = null!;
    private ContentView _newsContent = null!;
    private readonly LinkLabel[] _links = new LinkLabel[5];

    public MainForm() : this(new LauncherSettings(), LauncherPreferenceStore.GetPath(AppContext.BaseDirectory), AppContext.BaseDirectory) { }

    public MainForm(LauncherSettings settings, string configPath, string? installationDirectory = null)
    {
        _settings = settings;
        _configPath = configPath;
        _installationDirectory = installationDirectory ?? Path.GetDirectoryName(Environment.ProcessPath) ?? AppContext.BaseDirectory;
        BuildUi();
        Text = ReleaseConfiguration.LauncherName;
        TryLoadCredentials();
    }

    private string CredentialPath =>
        Path.Combine(_installationDirectory, "remembered-login.dat");

    private bool IsDesign => LicenseManager.UsageMode == LicenseUsageMode.Designtime || DesignMode;

    private void TryLoadCredentials()
    {
        if (IsDesign) return;
        try
        {
            var saved = CredentialStore.Load(CredentialPath);
            if (saved is null) return;
            _accountBox.Text = saved.Account;
            _passwordBox.Text = saved.Password;
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or CryptographicException or JsonException or ArgumentException)
        {
            AppendLog("无法读取已记住的登录信息，请重新输入账号密码。");
        }
    }

    private void RememberCredentials(string account, string password)
    {
        try { CredentialStore.Save(CredentialPath, account, password); }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or CryptographicException or ArgumentException)
        {
            AppendLog("本次登录信息未能保存，下次需要重新输入。");
        }
    }

    private async void OnShownLoad(object? sender, EventArgs e) => await RefreshListAsync();

    private async Task RefreshListAsync()
    {
        if (_busyCts is not null) return;
        using var cts = new CancellationTokenSource();
        _busyCts = cts;
        SetBusy(true);
        try
        {
            AppendLog("正在加载区服列表 …");
            _list = await new ServerListService(_http).LoadAsync(_settings.ListUrl, cts.Token, _settings.ListKey);
            _settings.ApplyServerList(_list);
            _online.Clear();
            _plan = null;
            var previous = (_serverBox.SelectedItem as GameServer)?.Endpoint.ToString();
            _serverBox.DataSource = _list.Servers.ToList();
            if (previous is not null)
            {
                for (var i = 0; i < _serverBox.Items.Count; i++)
                {
                    if (_serverBox.Items[i] is GameServer gs && gs.Endpoint.ToString() == previous)
                        _serverBox.SelectedIndex = i;
                }
            }

            AppendLog($"已加载 {_list.Servers.Count} 个区服。");
            await CheckUpdatesAsync(cts.Token);
            await LoadContentAsync(cts.Token);
            await ProbeOnlineAsync();
        }
        catch (OperationCanceledException)
        {
            AppendLog("列表加载已取消或超时。");
        }
        catch (Exception ex)
        {
            _serverBox.DataSource = null;
            _updateReady = false;
            AppendLog("列表加载失败：" + ex.Message);
        }
        finally
        {
            _busyCts = null;
            if (!_closing) SetBusy(false);
        }
    }

    private async void OnStartClick(object? sender, EventArgs e)
    {
        if (_busyCts is not null) return;
        using var cts = new CancellationTokenSource();
        _busyCts = cts;
        SetBusy(true);
        AccountSession? session = null;
        try
        {
            GameInstanceLimit.Default.EnsureCanStart();
            if (_serverBox.SelectedItem is not GameServer server)
                throw new InvalidOperationException("请先加载列表并选择区服。");

            var account = _accountBox.Text.Trim();
            var password = _passwordBox.Text;
            AccountSession.ValidateCredentials(account, password);
            if (string.IsNullOrWhiteSpace(_settings.ClientRoot))
                throw new InvalidOperationException("请先在右上角设置中选择客户端目录。");

            var currentStatus = await ServerStatusProbe.ProbeAsync(server.Endpoint, TimeSpan.FromSeconds(3), cts.Token);
            _online[server.Endpoint.ToString()] = currentStatus;
            if (!currentStatus.CanLogin) throw new InvalidOperationException(currentStatus.Description);

            _settings.ClientRoot = Path.GetFullPath(_settings.ClientRoot.Trim());
            _settings.Validate();
            GameLauncher.ValidateClient(_settings.ClientRoot);
            await CheckUpdatesAsync(cts.Token);
            if (!_updateReady)
                throw new InvalidOperationException("客户端需要更新，请先完成更新再进入游戏。");

            LauncherPreferenceStore.Save(_configPath, _settings);
            session = new AccountSession(AppendLog);
            var ticket = await session.LoginAndGetTicketAsync(
                ServerEndpoint.Parse(_settings.AccountServer),
                server, account, password, _settings.PromotionUuid,
                TimeSpan.FromSeconds(_settings.NetworkTimeoutSeconds), cts.Token);
            RememberCredentials(account, password);
            var process = await new GameLauncher(AppendLog).StartAsync(
                _settings, server, account, ticket, cts.Token, session.InvitationCode, ReleaseConfiguration.ClientKey);
            TrackGame(process, session);
            session = null;
        }
        catch (OperationCanceledException)
        {
            AppendLog("连接已取消或超时，请检查账号服务器状态。");
        }
        catch (Exception ex)
        {
            AppendLog("启动失败：" + ex.Message);
            if (!_closing)
                MessageBox.Show(this, ex.Message, "启动失败", MessageBoxButtons.OK, MessageBoxIcon.Exclamation);
        }
        finally
        {
            if (session is not null)
                await session.DisposeAsync();
            _busyCts = null;
            if (!_closing) SetBusy(false);
        }
    }

    private void TrackGame(Process process, AccountSession session)
    {
        var game = new RunningGame(process, session);
        _games.Add(game);
        game.MonitorTask = MonitorGameAsync(game);
        WindowState = FormWindowState.Minimized;
    }

    private async Task MonitorGameAsync(RunningGame game)
    {
        try
        {
            await game.Process.WaitForExitAsync(game.Lifetime.Token);
            AppendLog($"游戏 PID={game.Process.Id} 已退出，退出码 {game.Process.ExitCode}。");
        }
        catch (OperationCanceledException) { }
        catch (Exception ex) { AppendLog("游戏状态监控结束：" + ex.Message); }
        finally
        {
            _games.Remove(game);
            try { await game.Session.DisposeAsync(); }
            catch (Exception ex) { AppendLog("账号会话释放失败：" + ex.Message); }
            game.Process.Dispose();
            game.Lifetime.Dispose();
        }
    }

    private void SetBusy(bool busy)
    {
        foreach (Control c in new Control[] { _serverBox, _refreshButton, _startButton, _registerButton })
            c.Enabled = !busy;
        UpdatePrimaryButtons(busy);
        UseWaitCursor = busy;
    }

    private void UpdatePrimaryButtons(bool busy)
    {
        _startButton.Visible = _updateReady && !busy;
        var selected = _serverBox.SelectedItem as GameServer;
        _startButton.Enabled = _updateReady && !busy && selected is not null
            && _online.GetValueOrDefault(selected.Endpoint.ToString())?.CanLogin == true;
        _updateButton.Visible = !_updateReady && !busy;
        _updateButton.Enabled = !busy && _list is not null;
        _cancelButton.Visible = busy;
        _cancelButton.Enabled = busy;
        _cancelButton.Primary = _updating;
        _cancelButton.PrimaryAction = PrimaryButtonAction.CancelUpdate;
        if (busy) _cancelButton.BringToFront();
        AcceptButton = busy ? null : (_updateReady ? _startButton : _updateButton);
        CancelButton = busy ? _cancelButton : null;
    }

    private void AppendLog(string message)
    {
        if (_closing || IsDisposed) return;
        if (InvokeRequired)
        {
            try { BeginInvoke(() => AppendLog(message)); } catch (InvalidOperationException) { }
            return;
        }

        var endpoints = _list?.Servers.Select(s => s.Endpoint).ToList() ?? [];
        if (Uri.TryCreate("tcp://" + _settings.AccountServer, UriKind.Absolute, out var uri) && uri.Port > 0)
            endpoints.Add(new ServerEndpoint(uri.Host, uri.Port));
        message = LogRedactor.HideServerAddresses(message, endpoints);

        var line = $"{DateTime.Now:HH:mm:ss} {message}";
        _log.AppendLine(line);
        if (_log.Length > 100_000)
            _log.Remove(0, _log.Length - 80_000);
        _statusLabel.Text = message;

        try
        {
            var dir = Path.Combine(AppContext.BaseDirectory, "Logs");
            Directory.CreateDirectory(dir);
            File.AppendAllText(Path.Combine(dir, $"launcher-{DateTime.Now:yyyyMMdd}.log"), line + Environment.NewLine);
        }
        catch (IOException) { }
        catch (UnauthorizedAccessException) { }
    }

    private async void OnFormClosing(object? sender, FormClosingEventArgs e)
    {
        if (IsDesign || _closing) return;
        if (_busyCts is not null)
        {
            e.Cancel = true;
            _busyCts.Cancel();
            AppendLog("正在取消当前操作，结束后可关闭窗口。");
            return;
        }

        if (_games.Count > 0
            && MessageBox.Show(this, "游戏仍在运行。关闭登录器会断开这些账号的心跳连接，是否关闭？",
                "关闭登录器", MessageBoxButtons.YesNo, MessageBoxIcon.Question) != DialogResult.Yes)
        {
            e.Cancel = true;
            return;
        }

        e.Cancel = true;
        _closing = true;
        _probeCts.Cancel();
        var games = _games.ToArray();
        foreach (var g in games) g.Lifetime.Cancel();
        await Task.WhenAll(games.Select(g => g.MonitorTask));
        _http.Dispose();
        _updateHttp.Dispose();
        _contentCts?.Cancel();
        _contentCts?.Dispose();
        BeginInvoke(Close);
    }

    private async Task CheckUpdatesAsync(CancellationToken ct)
    {
        _updateReady = false;
        _plan = null;
        if (_list is null || _serverBox.SelectedItem is not GameServer server)
            return;
        if (string.IsNullOrWhiteSpace(_settings.ClientRoot) || !Directory.Exists(_settings.ClientRoot))
        {
            _titleLabel.Text = "请在设置中选择客户端目录";
            return;
        }

        _plan = await new ClientUpdateService(_updateHttp).CheckAsync(
            _settings.ClientRoot, _list.Updates, server.Name, new Progress<ClientUpdateProgress>(OnUpdateProgress), ct);
        _updateReady = _plan.Files.Count == 0;
        _progress.Value = _updateReady ? 100 : 0;
        _percentLabel.Text = _updateReady ? "100%" : "0%";
        _bytesLabel.Text = _updateReady ? "客户端文件校验完成" : $"待更新 {_plan.Files.Count} 个文件";
        _speedLabel.Text = "";
        _titleLabel.Text = _updateReady ? "客户端已是最新，可进入游戏" : "发现需要更新的客户端文件";
        AppendLog(_updateReady ? "客户端校验通过。" : $"发现 {_plan.Files.Count} 个待更新文件，请点击开始更新。");
    }

    private async void OnUpdateClick(object? sender, EventArgs e)
    {
        if (_busyCts is not null) return;
        if (GameInstanceLimit.Default.CountRunning() > 0)
        {
            AppendLog("请先退出所有游戏窗口再更新。");
            return;
        }

        using var cts = new CancellationTokenSource();
        _busyCts = cts;
        _updating = true;
        SetBusy(true);
        try
        {
            await CheckUpdatesAsync(cts.Token);
            if (_plan is null)
                throw new InvalidOperationException("请先选择有效的客户端目录和区服。");
            if (_plan.Files.Count > 0)
            {
                AppendLog("开始下载客户端更新 …");
                await new ClientUpdateService(_updateHttp).ApplyAsync(_plan, new Progress<ClientUpdateProgress>(OnUpdateProgress), cts.Token);
            }
            await CheckUpdatesAsync(cts.Token);
            AppendLog("客户端更新完成，可以进入游戏。");
        }
        catch (OperationCanceledException)
        {
            _updateReady = false;
            _titleLabel.Text = "更新已取消或连接超时，可重新开始";
            AppendLog("更新已取消或网络连接超时，原文件保持完整。");
        }
        catch (Exception ex)
        {
            _updateReady = false;
            _titleLabel.Text = "更新失败，请检查下载文件或列表校验值";
            AppendLog("更新失败：" + ex.Message);
            if (!_closing)
                MessageBox.Show(this, ex.Message, "客户端更新失败", MessageBoxButtons.OK, MessageBoxIcon.Exclamation);
        }
        finally
        {
            _busyCts = null;
            _updating = false;
            if (!_closing) SetBusy(false);
        }
    }

    private void OnUpdateProgress(ClientUpdateProgress p)
    {
        if (_closing || IsDisposed) return;
        var phase = p.Phase switch
        {
            ClientUpdatePhase.Checking => "正在校验",
            ClientUpdatePhase.Downloading => "正在下载",
            ClientUpdatePhase.Verifying => "验证下载文件",
            ClientUpdatePhase.Extracting => "正在解压",
            ClientUpdatePhase.Installing => "正在安装",
            _ => "更新完成"
        };
        _titleLabel.Text = p.FileName.Length == 0 ? phase : $"{phase}：{p.FileName} ({p.FileIndex}/{p.FileCount})";
        if (p.Phase is ClientUpdatePhase.Checking or ClientUpdatePhase.Downloading or ClientUpdatePhase.Completed)
        {
            _progress.Value = (int)Math.Clamp(p.Percent, 0, 100);
            _percentLabel.Text = $"{p.Percent:F0}%";
        }
        if (p.Phase == ClientUpdatePhase.Downloading)
        {
            _bytesLabel.Text = FormatBytes(p.BytesReceived) + " / " + (p.TotalBytes.HasValue ? FormatBytes(p.TotalBytes.Value) : "未知大小");
            _speedLabel.Text = FormatBytes((long)p.BytesPerSecond) + "/s";
        }
    }

    private static string FormatBytes(long value) => value switch
    {
        < 1024 => value + " B",
        < 1048576 => $"{value / 1024.0:F1} KB",
        < 1073741824 => $"{value / 1048576.0:F2} MB",
        _ => $"{value / 1073741824.0:F2} GB"
    };

    private async Task LoadContentAsync(CancellationToken ct)
    {
        foreach (var link in _links)
            link.Enabled = ResolveLink(link.Tag as string) is not null;
        await Task.WhenAll(
            _focusContent.LoadPageAsync(ResolveLink("焦点"), _http, ct),
            _newsContent.LoadPageAsync(ResolveLink(_newsTab), _http, ct));
    }

    private string? ResolveLink(string? key)
    {
        if (key is null || _list is null) return null;
        return _list.Links.TryGetValue(key, out var url) ? url : null;
    }

    private async Task ProbeOnlineAsync()
    {
        if (_probeBusy || _closing || IsDisposed || _list is null) return;
        _probeBusy = true;
        var snapshot = _list;
        var ct = _probeCts.Token;
        using var gate = new SemaphoreSlim(8);
        try
        {
            await Task.WhenAll(snapshot.Servers.Select(s => s.Endpoint).Distinct().Select(async endpoint =>
            {
                await gate.WaitAsync(ct);
                ServerStatusResult? status = null;
                try
                {
                    status = await ServerStatusProbe.ProbeAsync(endpoint, TimeSpan.FromSeconds(3), ct);
                }
                finally { gate.Release(); }

                if (!_closing && !IsDisposed && ReferenceEquals(snapshot, _list))
                {
                    var previous = _online.GetValueOrDefault(endpoint.ToString());
                    _online[endpoint.ToString()] = status!;
                    _serverBox.Invalidate();
                    UpdatePrimaryButtons(_busyCts is not null);
                    if (_serverBox.SelectedItem is GameServer selected && selected.Endpoint.Equals(endpoint)
                        && previous?.Availability != status!.Availability)
                        AppendLog(status.Description);
                }
            }));
        }
        catch (OperationCanceledException) { }
        finally { _probeBusy = false; }
    }

    [DllImport("user32.dll")] private static extern bool ReleaseCapture();
    [DllImport("user32.dll")] private static extern IntPtr SendMessage(IntPtr hWnd, uint msg, IntPtr wParam, IntPtr lParam);

    private void BeginDrag(object? sender, MouseEventArgs e)
    {
        if (e.Button != MouseButtons.Left) return;
        ReleaseCapture();
        SendMessage(Handle, 161, (IntPtr)2, IntPtr.Zero);
    }

    protected override void OnShown(EventArgs e)
    {
        if (IsDesign) { base.OnShown(e); return; }

        var area = Screen.FromControl(this).WorkingArea;
        var scale = Math.Min(1f, Math.Min((area.Width - 20f) / Width, (area.Height - 20f) / Height));
        if (scale < 1f) Scale(new SizeF(scale, scale));

        using (var path = new GraphicsPath(FillMode.Winding))
        {
            var bitmap = (Bitmap)UiTheme.Asset("background.png");
            var sx = ClientSize.Width / 1261f;
            var sy = ClientSize.Height / 710f;
            for (var y = 0; y < 710; y++)
            {
                var start = -1;
                for (var x = 0; x <= 1261; x++)
                {
                    var opaque = x < 1261 && bitmap.GetPixel(x, y).A >= 64;
                    if (opaque && start < 0) start = x;
                    if (!opaque && start >= 0)
                    {
                        path.AddRectangle(new RectangleF(start * sx, y * sy, (x - start) * sx, sy + 0.1f));
                        start = -1;
                    }
                }
            }
            Region = new Region(path);
        }

        Location = new Point(area.Left + (area.Width - Width) / 2, area.Top + (area.Height - Height) / 2);
        base.OnShown(e);
        _probeTimer = new System.Windows.Forms.Timer { Interval = 30_000 };
        _probeTimer.Tick += async (_, _) => await ProbeOnlineAsync();
        _probeTimer.Start();
        Disposed += (_, _) =>
        {
            _probeCts.Cancel();
            _probeCts.Dispose();
        };
    }

    protected override void OnPaintBackground(PaintEventArgs e)
    {
        if (IsDesign) { base.OnPaintBackground(e); return; }
        e.Graphics.Clear(UiTheme.Panel);
        e.Graphics.DrawImage(UiTheme.Asset("background.png"),
            new Rectangle(0, 0, ClientSize.Width, ClientSize.Height),
            new Rectangle(0, 0, 1261, 710), GraphicsUnit.Pixel);
    }

    private void BuildUi()
    {
        SuspendLayout();
        AutoScaleDimensions = new SizeF(96f, 96f);
        AutoScaleMode = AutoScaleMode.Dpi;
        BackColor = UiTheme.Panel;
        ClientSize = new Size(1261, 710);
        Font = new Font(UiTheme.FontName, 10f);
        FormBorderStyle = FormBorderStyle.None;
        MaximizeBox = false;
        ShowIcon = true;
        ShowInTaskbar = true;
        StartPosition = FormStartPosition.CenterScreen;
        DoubleBuffered = true;
        Icon = LoadWindowIcon();

        _loginCard = new SkinCard { Location = new Point(343, 460), Size = new Size(865, 224), BackColor = UiTheme.Panel };
        try
        {
            _loginCard.BackgroundImage = UiTheme.Asset("select_area_back.png");
            _loginCard.BackgroundImageLayout = ImageLayout.Stretch;
        }
        catch { }

        _accountBox = UiTheme.MakeTextBox();
        _passwordBox = UiTheme.MakeTextBox(true);
        var accountPanel = UiTheme.WrapField(_accountBox, new Rectangle(75, 50, 170, 38));
        var passwordPanel = UiTheme.WrapField(_passwordBox, new Rectangle(306, 50, 170, 38));
        _accountBox.TabIndex = 0;
        _passwordBox.TabIndex = 1;

        _serverBox = new ComboBox
        {
            Location = new Point(124, 10),
            Size = new Size(370, 32),
            BackColor = UiTheme.Field,
            ForeColor = UiTheme.Text,
            DrawMode = DrawMode.OwnerDrawFixed,
            ItemHeight = 26,
            IntegralHeight = false,
            DropDownStyle = ComboBoxStyle.DropDownList,
            FlatStyle = FlatStyle.Flat,
            TabIndex = 2
        };
        _serverBox.DrawItem += OnDrawServer;
        _serverBox.SelectedIndexChanged += async (_, _) =>
        {
            if (_busyCts is not null || _list is null || IsDesign) return;
            using var cts = new CancellationTokenSource();
            _busyCts = cts;
            SetBusy(true);
            try { await CheckUpdatesAsync(cts.Token); }
            catch (OperationCanceledException) { }
            catch (Exception ex) { _updateReady = false; AppendLog("校验失败：" + ex.Message); }
            finally { _busyCts = null; if (!_closing) SetBusy(false); }
        };

        _registerButton = new SkinButton { Text = "注册账号", Location = new Point(492, 50), Size = new Size(102, 38), TabIndex = 3 };
        _registerButton.Click += OnRegisterClick;
        _refreshButton = new SkinButton { Text = "刷新区服", Location = new Point(660, 10), Size = new Size(142, 30), TabIndex = 5 };
        _refreshButton.Click += async (_, _) => await RefreshListAsync();
        var logsButton = new SkinButton { Text = "运行日志", Location = new Point(742, 186), Size = new Size(90, 26), TabIndex = 6 };
        logsButton.Click += OnLogsClick;

        _startButton = new SkinButton
        {
            Text = "进入游戏", Location = new Point(545, 105), Size = new Size(287, 59),
            TabIndex = 4, Primary = true, AccessibleName = "进入游戏（64 位）"
        };
        _startButton.Click += OnStartClick;
        _cancelButton = new SkinButton
        {
            Text = "取消操作", Location = new Point(545, 105), Size = new Size(287, 59),
            TabIndex = 4, Visible = false, Enabled = false
        };
        _cancelButton.Click += (_, _) => _busyCts?.Cancel();
        _updateButton = new SkinButton
        {
            Text = "开始更新", Location = new Point(545, 105), Size = new Size(287, 59),
            Primary = true, PrimaryAction = PrimaryButtonAction.Update
        };
        _updateButton.Click += OnUpdateClick;

        _settingsButton = new SkinButton
        {
            WindowGlyph = WindowButtonGlyph.Settings, Location = new Point(1080, 90), Size = new Size(36, 36),
            AccessibleName = "设置", TabIndex = 7, Visible = false, Enabled = false, TabStop = false
        };
        var minimize = new SkinButton
        {
            WindowGlyph = WindowButtonGlyph.Minimize, Location = new Point(1124, 90), Size = new Size(36, 36),
            AccessibleName = "最小化", TabIndex = 8
        };
        minimize.Click += (_, _) => WindowState = FormWindowState.Minimized;
        var close = new SkinButton
        {
            WindowGlyph = WindowButtonGlyph.Close, Location = new Point(1168, 90), Size = new Size(36, 36),
            AccessibleName = "关闭", TabIndex = 9
        };
        close.Click += (_, _) => Close();

        _titleLabel = UiTheme.MakeLabel("正在检查客户端更新 …", 10f, UiTheme.Accent, new Rectangle(30, 101, 466, 23));
        var accountLabel = UiTheme.MakeLabel("账号", 10f, UiTheme.Muted, new Rectangle(30, 59, 42, 22));
        var passwordLabel = UiTheme.MakeLabel("密码", 10f, UiTheme.Muted, new Rectangle(260, 59, 42, 22));
        var serverLabel = UiTheme.MakeLabel("当前服务器：", 9f, UiTheme.Text, new Rectangle(30, 15, 90, 24));
        var modeLabel = UiTheme.MakeLabel("●  64 位客户端已启用", 9f, UiTheme.Accent, new Rectangle(612, 60, 210, 22));
        _statusLabel = UiTheme.MakeLabel("准备加载区服列表 …", 9f, UiTheme.Accent, new Rectangle(30, 190, 690, 22));
        var separator = new Panel { Location = new Point(30, 95), Size = new Size(802, 1), BackColor = UiTheme.Border };

        _progress = new SkinProgressBar { Location = new Point(30, 129), Size = new Size(466, 20) };
        _percentLabel = UiTheme.MakeLabel("0%", 9f, UiTheme.Accent, new Rectangle(30, 158, 80, 22));
        _bytesLabel = UiTheme.MakeLabel("等待检查更新", 9f, UiTheme.Accent, new Rectangle(120, 158, 200, 22));
        _speedLabel = UiTheme.MakeLabel("", 9f, UiTheme.Accent, new Rectangle(330, 158, 166, 22));
        _speedLabel.TextAlign = ContentAlignment.TopRight;

        var logo = new PictureBox
        {
            Location = new Point(342, 74), Size = new Size(192, 76),
            BackColor = Color.Transparent, SizeMode = PictureBoxSizeMode.Zoom, TabStop = false
        };
        try { logo.Image = UiTheme.Asset("logo.png"); } catch { }
        logo.MouseDown += BeginDrag;

        _loginCard.Controls.AddRange([
            _titleLabel, accountLabel, accountPanel, passwordLabel, passwordPanel, _registerButton,
            _startButton, _cancelButton, _updateButton, serverLabel, _serverBox, modeLabel,
            _refreshButton, logsButton, _statusLabel, separator, _progress, _percentLabel, _bytesLabel, _speedLabel
        ]);

        var focusCard = new SkinCard { Location = new Point(343, 172), Size = new Size(390, 273) };
        _focusContent = new ContentView { Location = new Point(14, 44), Size = new Size(362, 211) };
        focusCard.Controls.Add(_focusContent);
        focusCard.Controls.Add(UiTheme.MakeLabel("焦点", 11f, UiTheme.Accent, new Rectangle(14, 12, 336, 24), FontStyle.Bold));

        var newsCard = new SkinCard { Location = new Point(743, 172), Size = new Size(465, 273) };
        _newsContent = new ContentView { Location = new Point(14, 52), Size = new Size(437, 205) };
        var tabActivity = MakeTab("活动", new Point(14, 10));
        var tabNotice = MakeTab("通告", new Point(90, 10));
        var tabAnnounce = MakeTab("公告", new Point(166, 10));
        var more = new SkinButton { Text = "更多", Location = new Point(350, 10), Size = new Size(96, 28) };
        more.Click += (_, _) => OpenExternal(ResolveLink("更多"));
        newsCard.Controls.AddRange([_newsContent, tabActivity, tabNotice, tabAnnounce, more]);

        string[] linkNames = ["游戏官网", "游戏充值", "客服中心", "资料站", "客户端更新FAQ"];
        int[] linkXs = [563, 670, 777, 884, 977];
        int[] linkWidths = [100, 100, 100, 80, 220];
        for (var i = 0; i < linkNames.Length; i++)
        {
            _links[i] = new LinkLabel
            {
                Location = new Point(linkXs[i], 137),
                Size = new Size(linkWidths[i], 25),
                Text = linkNames[i],
                Tag = linkNames[i],
                BackColor = Color.Transparent,
                LinkColor = Color.FromArgb(88, 62, 29),
                ActiveLinkColor = UiTheme.Accent,
                LinkBehavior = LinkBehavior.NeverUnderline,
                Font = new Font(UiTheme.FontName, 11f)
            };
            _links[i].LinkClicked += OnLinkClicked;
            Controls.Add(_links[i]);
        }

        Controls.AddRange([_loginCard, logo, minimize, close, focusCard, newsCard]);
        AcceptButton = _startButton;
        Shown += OnShownLoad;
        FormClosing += OnFormClosing;
        MouseDown += BeginDrag;
        ResumeLayout(false);
        UpdatePrimaryButtons(false);

        SkinButton MakeTab(string text, Point location)
        {
            var btn = new SkinButton { Text = text, Location = location, Size = new Size(64, 28), Tag = text };
            btn.Click += async (_, _) =>
            {
                _newsTab = text;
                _contentCts?.Cancel();
                _contentCts?.Dispose();
                _contentCts = new CancellationTokenSource();
                await _newsContent.LoadPageAsync(ResolveLink(text), _http, _contentCts.Token);
            };
            return btn;
        }
    }

    private void OnLinkClicked(object? sender, LinkLabelLinkClickedEventArgs e)
    {
        if (sender is Control c && c.Tag is string key)
            OpenExternal(ResolveLink(key));
    }

    private void OpenExternal(string? url)
    {
        if (url is null) return;
        try
        {
            Process.Start(new ProcessStartInfo(url) { UseShellExecute = true });
        }
        catch (Exception ex)
        {
            AppendLog("无法打开链接：" + ex.Message);
        }
    }

    private void OnDrawServer(object? sender, DrawItemEventArgs e)
    {
        if (e.Index < 0 || _serverBox.Items[e.Index] is not GameServer server) return;
        var selected = (e.State & DrawItemState.Selected) != 0;
        e.Graphics.DrawImage(UiTheme.Asset(selected ? "area_item_back_hover.png" : "area_item_back.png"), e.Bounds);
        using var font = new Font(UiTheme.FontName, 9f, FontStyle.Bold);
        var rect = Rectangle.Inflate(e.Bounds, -9, 0);
        var flags = TextFormatFlags.EndEllipsis | TextFormatFlags.SingleLine | TextFormatFlags.VerticalCenter | TextFormatFlags.NoPadding;
        var nameBounds = new Rectangle(rect.X, rect.Y, Math.Max(1, rect.Width - 70), rect.Height);
        TextRenderer.DrawText(e.Graphics, server.DisplayName, font, nameBounds,
            selected ? Color.FromArgb(65, 43, 19) : UiTheme.Text, flags);
        var nameWidth = Math.Min(nameBounds.Width,
            TextRenderer.MeasureText(e.Graphics, server.DisplayName, font, new Size(int.MaxValue, rect.Height),
                TextFormatFlags.SingleLine | TextFormatFlags.NoPadding).Width);
        var state = _online.GetValueOrDefault(server.Endpoint.ToString());
        var text = state?.Label ?? "检测中";
        var color = state?.Availability switch
        {
            ServerAvailability.Ready => Color.FromArgb(45, 175, 75),
            ServerAvailability.Offline => Color.FromArgb(235, 65, 65),
            ServerAvailability.Maintenance or ServerAvailability.Initializing or ServerAvailability.Reachable => Color.FromArgb(210, 145, 35),
            _ => UiTheme.Muted
        };
        TextRenderer.DrawText(e.Graphics, text, font, new Rectangle(rect.X + nameWidth + 14, rect.Y, 60, rect.Height), color, flags);
        if ((e.State & DrawItemState.Focus) != 0)
            e.DrawFocusRectangle();
    }

    private void OnLogsClick(object? sender, EventArgs e)
    {
        using var dlg = new BorderlessDialog("运行日志", new Size(740, 430));
        var box = new TextBox
        {
            Dock = DockStyle.Fill,
            ReadOnly = true,
            Multiline = true,
            ScrollBars = ScrollBars.Vertical,
            BackColor = UiTheme.Field,
            ForeColor = UiTheme.Text,
            Text = _log.ToString(),
            BorderStyle = BorderStyle.None,
            Font = new Font(UiTheme.FontName, 9f)
        };
        dlg.Padding = new Padding(20, 54, 20, 20);
        dlg.Controls.Add(box);
        dlg.Controls.Add(UiTheme.MakeLabel("运行日志", 12f, UiTheme.Accent, new Rectangle(20, 14, 500, 30)));
        box.SelectionStart = box.TextLength;
        box.ScrollToCaret();
        dlg.ShowDialog(this);
    }

    private void OnRegisterClick(object? sender, EventArgs e)
    {
        if (_serverBox.SelectedItem is not GameServer server)
        {
            MessageBox.Show(this, "请先选择区服。", "注册账号");
            return;
        }

        try
        {
            using var dlg = new RegisterDialog(ServerEndpoint.Parse(_settings.AccountServer), server, _settings);
            if (dlg.ShowDialog(this) == DialogResult.OK)
            {
                _accountBox.Text = dlg.CreatedAccount;
                _passwordBox.Clear();
                _passwordBox.Focus();
                AppendLog("账号注册成功，请输入密码后进入游戏。");
            }
        }
        catch (Exception ex)
        {
            MessageBox.Show(this, ex.Message, "无法打开注册窗口");
        }
    }

    private static Icon? LoadWindowIcon()
    {
        try
        {
            using var stream = typeof(MainForm).Assembly.GetManifestResourceStream("Wushuang.Launcher.app.ico");
            if (stream is not null)
            {
                using var icon = new Icon(stream);
                return (Icon)icon.Clone();
            }
        }
        catch { /* ignore */ }

        try
        {
            var path = Environment.ProcessPath;
            if (!string.IsNullOrWhiteSpace(path) && File.Exists(path))
                return Icon.ExtractAssociatedIcon(path);
        }
        catch { /* ignore */ }

        try
        {
            foreach (var dir in new[]
                     {
                         AppContext.BaseDirectory,
                         Path.GetDirectoryName(Environment.ProcessPath) ?? ""
                     })
            {
                if (string.IsNullOrWhiteSpace(dir)) continue;
                var ico = Path.Combine(dir, "app.ico");
                if (File.Exists(ico))
                    return new Icon(ico);
            }
        }
        catch { /* ignore */ }

        return null;
    }
}

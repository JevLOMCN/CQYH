using System.ComponentModel;

using System.Diagnostics;

using System.Drawing.Drawing2D;

using System.Net.Sockets;

using System.Runtime.InteropServices;

using System.Text;

using Wushuang.Launcher.Core;



namespace Wushuang.Launcher;



public sealed class MainForm : Form

{

    private sealed class RunningGame(Process process)

    {

        public Process Process { get; } = process;

        public CancellationTokenSource Lifetime { get; } = new();

        public Task MonitorTask { get; set; } = Task.CompletedTask;

    }



    private readonly LauncherSettings _settings;

    private readonly string _configPath;

    private readonly HttpClient _http = new() { Timeout = TimeSpan.FromSeconds(20) };

    private readonly HttpClient _updateHttp = new() { Timeout = Timeout.InfiniteTimeSpan };

    private readonly List<RunningGame> _games = [];



    private readonly Dictionary<string, bool?> _online = new(StringComparer.OrdinalIgnoreCase);

    private readonly CancellationTokenSource _probeCts = new();



    private CancellationTokenSource? _busyCts;

    private CancellationTokenSource? _contentCts;

    private bool _closing;

    private bool _probeBusy;

    private bool _updateReady;

    private bool _updating;

    private ServerListResult? _list;

    

    private string _newsTab = "活动";

    private System.Windows.Forms.Timer? _probeTimer;



    private SkinCard _loginCard = null!;

    private ComboBox _serverBox = null!;

    private SkinButton _startButton = null!;

    private SkinButton _cancelButton = null!;

    private SkinButton _updateButton = null!;

    private SkinButton _refreshButton = null!;

    private SkinButton _registerButton = null!;

    private Label _titleLabel = null!;

    private Label _statusLabel = null!;

    private SkinProgressBar _progress = null!;

    private Label _percentLabel = null!;

    private Label _bytesLabel = null!;

    private Label _speedLabel = null!;

    private ContentView _focusContent = null!;

    private ContentView _newsContent = null!;

    private readonly LinkLabel[] _links = new LinkLabel[5];



    public MainForm() : this(new LauncherSettings(), Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "CQYHLauncher", "designer.dat")) { }



    public MainForm(LauncherSettings settings, string configPath)

    {

        _settings = settings;

        _configPath = configPath;

        BuildUi();

        Text = ReleaseConfiguration.LauncherName;

    }



    private bool IsDesign => LicenseManager.UsageMode == LicenseUsageMode.Designtime || DesignMode;



    private async void OnShownLoad(object? sender, EventArgs e)
    {
        // Acknowledge the replacement immediately, before any network waits.
        var receipt = LauncherUpdate.AcceptHandoff();
        if (receipt == false) { Close(); return; }
        _handoff = receipt == true;
        await RefreshListAsync();
    }

    private bool ChooseDirectory()
    {
        var root = _settings.ClientRoot;
        if (Directory.Exists(Path.Combine(root,"MMOGame")) && Directory.Exists(Path.Combine(root,"Binaries"))) return true;
        bool IsEmpty(string dir) => !Directory.EnumerateFileSystemEntries(dir).Any(p =>
            !CloudPlan.Eq.Equals(p,Environment.ProcessPath) && !CloudPlan.Eq.Equals(Path.GetFileName(p),".cqyh") &&
            !p.StartsWith(Environment.ProcessPath+".previous-",StringComparison.OrdinalIgnoreCase));
        if (File.Exists(Path.Combine(root,".cqyh","accepted.json"))) return true;
        if (!CloudPlan.Eq.Equals(root.TrimEnd('\\'),Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory).TrimEnd('\\'))
            && !CloudPlan.Eq.Equals(Path.GetFileName(root.TrimEnd('\\')),"Downloads") &&
            Path.GetPathRoot(root)!=root && IsEmpty(root)) return true;
        using var picker=new FolderBrowserDialog { Description="请选择一个空的安装文件夹，或选择已有七职业客户端目录",UseDescriptionForTitle=true };
        if (picker.ShowDialog(this)!=DialogResult.OK) throw new OperationCanceledException();
        var dir=picker.SelectedPath;
        if (!IsEmpty(dir)&&!(Directory.Exists(Path.Combine(dir,"MMOGame"))&&Directory.Exists(Path.Combine(dir,"Binaries"))))
            throw new IOException("请选择空目录或游戏目录");
        string self=Environment.ProcessPath!;
        string dst=Path.Combine(dir,Path.GetFileName(self));
        if (CloudPlan.Eq.Equals(self,dst)) throw new IOException("请选择独立的游戏目录");
        if(File.Exists(dst)) throw new IOException("请直接打开所选目录中的登录器");
        File.Copy(self,dst,false);
        Process.Start(new ProcessStartInfo(dst){WorkingDirectory=dir,UseShellExecute=true});
        return false;
    }

    private bool _cloudReady;
    private bool _handoff;
    private async Task<List<CloudFile>> ScanWithProgressAsync(CloudInstall install,CloudPlan plan,bool final,CancellationToken ct)
    {
        bool show=true;
        _titleLabel.Text=final?"正在复核已安装文件":"正在校验客户端文件";
        _bytesLabel.Text=$"已校验 0 / {plan.Files.Count} 个文件";
        _progress.Value=0;
        _percentLabel.Text="0%";
        _speedLabel.Text="";
        var meter=new Progress<CloudInstall.ScanProgress>(p=>
        {
            if(!show||IsDisposed||_closing||ct.IsCancellationRequested)return;
            _statusLabel.Text="当前文件  "+p.Name;
            _bytesLabel.Text=$"已校验 {p.Completed} / {p.Count} 个文件";
            _speedLabel.Text=p.FilePercent is int pct?$"当前文件 {pct}%":"";
            _progress.Value=(int)Math.Min(100,p.Checked*100/Math.Max(1,p.Total));
            _percentLabel.Text=_progress.Value+"%";
        });
        try {return await Task.Run(()=>install.ScanAsync(plan,ct,meter),ct);}
        finally {show=false;_speedLabel.Text="";}
    }

    private async Task<bool> SyncCloudAsync(CancellationToken ct)
    {
        _cloudReady=false;
        if (!ChooseDirectory())return true;
        var root=_settings.ClientRoot;
        _titleLabel.Text="正在连接更新服务";
        _bytesLabel.Text="正在验证连接";
        var sites=await CloudSites.LoadAsync(new Uri(ReleaseConfiguration.ListUrl),root,ct);
        using var share=new Share(sites.Primary);
        var install=new CloudInstall(root,share);
        _titleLabel.Text="正在检查可用更新";
        _bytesLabel.Text="正在验证更新信息";
        _statusLabel.Text="首次安装会自动下载客户端，取消后可继续。";
        CloudPlan plan;
        try {plan=await install.ReadAsync(ct);}
        catch(Exception error) when(sites.Backup!=null && !ct.IsCancellationRequested &&
            error is HttpRequestException or IOException or OperationCanceledException or InvalidOperationException or ShareCodeException)
        {
            _titleLabel.Text="正在重新连接更新服务";
            share.Switch(sites.Backup);
            plan=await install.ReadAsync(ct);
        }
        var v=typeof(MainForm).Assembly.GetName().Version!;
        var version=new Version(v.Major,v.Minor,v.Build);
        bool Busy()=>GameInstanceLimit.Default.CountRunning()>0 || _games.Count!=0;
        if(plan.Version>version)
        {
            if(_handoff||Busy())throw new IOException("请先退出游戏，再重新打开登录器");
            return await LauncherUpdate.CheckAsync(install,plan,version,Busy,(text,pct)=>{
                _titleLabel.Text=text;
                _bytesLabel.Text=pct==100?"请稍候，登录器将自动重启":"正在下载登录器";
                _statusLabel.Text="校验完成后将自动重启。";
                _percentLabel.Text=pct+"%";_progress.Value=pct;
            },ct);
        }
        _titleLabel.Text="正在核对客户端文件";
        _bytesLabel.Text=plan.Files.Count+" 个文件";
        _statusLabel.Text="首次检查会校验完整文件，后续只复核有变化的文件。";
        var changes=await ScanWithProgressAsync(install,plan,false,ct);
        if(changes.Count>0)
        {
            var total=changes.Sum(x=>x.Size);
            _titleLabel.Text=ClientRootDirectory.MissingFiles(root).Length>0?"正在安装完整客户端":"正在更新客户端";
            _statusLabel.Text=$"待安装 {changes.Count} 个文件，共 {total/1048576d:F1} MB。取消后可续传。";
            _bytesLabel.Text="正在获取文件列表";
            _progress.Value=0;_percentLabel.Text="0%";
            var timer=Stopwatch.StartNew();
            long last=0;
            bool show=true;
            var meter=new Progress<(long done,long size)>(p=>{
                if(!show||_closing||IsDisposed)return;
                _progress.Value=(int)(p.done*100/Math.Max(1,p.size));
                _percentLabel.Text=_progress.Value+"%";
                _bytesLabel.Text=$"{p.done/1048576d:F1} / {p.size/1048576d:F1} MB";
                if(timer.ElapsedMilliseconds>=1000)
                {
                    _speedLabel.Text=$"{Math.Max(0,p.done-last)/1048576d/timer.Elapsed.TotalSeconds:F2} MB/s";
                    last=p.done;timer.Restart();
                }
                if(p.done==p.size)_titleLabel.Text="正在校验并安装文件";
            });
            var normalStatus=_statusLabel.Text;
            var active=new Dictionary<string,int>();
            IProgress<(string name,int percent)> verifying=new Progress<(string name,int percent)>(v=>{
                if(!show||IsDisposed||_closing||ct.IsCancellationRequested)return;
                if(v.percent<0)active.Remove(v.name);else active[v.name]=v.percent;
                var current=active.LastOrDefault();
                _statusLabel.Text=active.Count==0?normalStatus:$"正在校验  {current.Key}    {current.Value}%";
            });
            install.DownloadVerification=(name,pct)=>verifying.Report((name,pct));
            try {await install.InstallAsync(changes,Busy,(a,b)=>((IProgress<(long,long)>)meter).Report((a,b)),ct);}
            finally {show=false;install.DownloadVerification=null;_speedLabel.Text="";}
            _titleLabel.Text="正在复核已安装文件";
            if((await ScanWithProgressAsync(install,plan,true,ct)).Count!=0)throw new InvalidDataException("安装后文件校验失败");
        }
        _handoff=false;
        _cloudReady=true;
        return false;
    }


    private async Task RefreshListAsync()
    {
        if (_busyCts is not null) return;
        using var cts = new CancellationTokenSource();
        _busyCts = cts;
        SetBusy(true);
        bool switched = false;
        _cloudReady=false;
        _updateReady = false;
        _titleLabel.Text = "正在加载区服和公告";
        _bytesLabel.Text = "正在连接区服列表";
        _percentLabel.Text = "0%";
        _progress.Value = 0;
        try
        {
            try
            {
                AppendLog("正在加载区服列表 …");
                _list = await new ServerListService(_http).LoadAsync(_settings.ListUrl, cts.Token, _settings.ListKey);
                _online.Clear();
                
                var previous = (_serverBox.SelectedItem as GameServer)?.Endpoint.ToString();
                _serverBox.DisplayMember = nameof(GameServer.DisplayName);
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
                _bytesLabel.Text = "正在加载焦点和公告";
                await Task.WhenAll(ProbeOnlineAsync(), LoadContentAsync(cts.Token));
            }
            catch (Exception ex) when (ex is not OutOfMemoryException && !cts.IsCancellationRequested)
            {
                _list = null;
                _serverBox.DataSource = null;
                AppendLog("列表加载失败：" + ex.Message);
            }
            cts.Token.ThrowIfCancellationRequested();
            if (_closing || IsDisposed) return;
            if (!_closing)
            {
                Refresh();
                switched = await SyncCloudAsync(cts.Token);
                if (switched) return;
            }
            cts.Token.ThrowIfCancellationRequested();
            _progress.Value = 0;
            _percentLabel.Text = "0%";
            _bytesLabel.Text = "";
            if (_list is null)
            {
                _titleLabel.Text = "区服列表加载失败";
                _statusLabel.Text = "请检查网络后刷新区服。";
                return;
            }
            _titleLabel.Text = "正在检查客户端更新 …";
            _statusLabel.Text = "请选择区服。";
            await CheckUpdatesAsync(cts.Token);
        }
        catch (OperationCanceledException)
        {
            _titleLabel.Text = "本次操作已取消或超时";
            _bytesLabel.Text = "";
            _statusLabel.Text = "可刷新区服或重新打开登录器重试。";
        }
        catch (Exception ex)
        {
            _updateReady = false;
            _titleLabel.Text = ex switch
            {
                SiteConfigException => "暂时无法连接更新服务，请稍后重试（U01）",
                ShareCodeException => "暂时无法获取更新，请联系管理员（U02）",
                FileNotFoundException => "更新文件暂不可用，请稍后重试（U03）",
                System.Security.Cryptography.CryptographicException => "更新验证失败，请联系管理员（U04）",
                OperationCanceledException => "下载已暂停，可继续更新",
                InvalidDataException => "更新文件校验失败，请重新下载（U05）",
                IOException io when io.Message is "磁盘空间不足" or "请选择空目录或游戏目录" or "请先退出游戏，再重新打开登录器" or "请直接打开所选目录中的登录器" or "请选择独立的游戏目录" or "请先退出游戏" => io.Message,
                UnauthorizedAccessException => "目录无法写入，请检查权限（U10）",
                IOException io when io.Message.EndsWith("（U06）") => io.Message,
                IOException io when (io.HResult & 65535) is 32 or 33 => "文件被占用，请退出游戏和其他登录器（U11）",
                IOException io when (io.HResult & 65535) is 112 or 39 => "磁盘空间不足（U12）",
                _ => "更新未完成，请重试（U13-"+ex.HResult.ToString("X8")+"）"
            };
            _bytesLabel.Text="";
            _speedLabel.Text="";
            _statusLabel.Text="点击开始更新重试，已下载的内容可继续使用。";
        }
        finally

        {

            _busyCts = null;

            if (switched) Close();
            else if (!_closing && !IsDisposed) SetBusy(false);

        }

    }




    readonly TextBox launchAccount = new() { MaxLength=32, AccessibleName="游戏账号", TabIndex=0 };
    readonly TextBox launchPassword = new() { UseSystemPasswordChar=true, ImeMode=ImeMode.Disable, AccessibleName="游戏密码", TabIndex=1 };
    string LastAccountFile => Path.Combine(Path.GetDirectoryName(_configPath)!, "last-account.dat");
    void RememberAccount(string name){
        try{
            Directory.CreateDirectory(Path.GetDirectoryName(LastAccountFile)!);
            var data=System.Security.Cryptography.ProtectedData.Protect(Encoding.UTF8.GetBytes(name),null,System.Security.Cryptography.DataProtectionScope.CurrentUser);
            File.WriteAllBytes(LastAccountFile,data);
        }catch(Exception ex) when(ex is IOException or UnauthorizedAccessException or System.Security.Cryptography.CryptographicException){AppendLog("当前无法保存上次登录账号。");}
    }
    bool CheckLogin(){
        if(!System.Text.RegularExpressions.Regex.IsMatch(launchAccount.Text.Trim(),@"\A[a-zA-Z0-9_]{1,32}\z")){
            _statusLabel.Text="请输入账号，限 1 至 32 位字母、数字或下划线";launchAccount.Focus();return false;
        }
        if(launchPassword.Text.Length==0||launchPassword.Text.Any(c=>char.IsControl(c)||c=='/')){
            _statusLabel.Text="请输入密码，不能含斜杠或控制符";launchPassword.Focus();return false;
        }
        return true;
    }
    void InstallLoginFields(){
        try{
            if(File.Exists(LastAccountFile)){
                var text=Encoding.UTF8.GetString(System.Security.Cryptography.ProtectedData.Unprotect(File.ReadAllBytes(LastAccountFile),null,System.Security.Cryptography.DataProtectionScope.CurrentUser));
                if(System.Text.RegularExpressions.Regex.IsMatch(text,@"\A[a-zA-Z0-9_]{1,32}\z"))launchAccount.Text=text;
            }
        }catch(Exception ex) when(ex is IOException or UnauthorizedAccessException or System.Security.Cryptography.CryptographicException){}
        void Field(TextBox input,string label,int x,int index){
            var host=new Panel { Bounds=new Rectangle(x,51,261,34),BackColor=Color.FromArgb(12,24,37),TabIndex=index };
            host.Paint+=(_,e)=>{
                using var pen=new Pen(input.Focused?Color.FromArgb(96,224,255):Color.FromArgb(74,108,132));
                e.Graphics.DrawRectangle(pen,0,0,host.Width-1,host.Height-1);
                e.Graphics.DrawLine(pen,53,9,53,25);
            };
            var caption=UiTheme.MakeLabel(label,9.5f,Color.FromArgb(255,211,135),new Rectangle(10,5,40,24));
            caption.Click+=(_,_)=>input.Focus();
            input.Font=new Font("Microsoft YaHei UI",10f);input.BorderStyle=BorderStyle.None;
            input.BackColor=host.BackColor;input.ForeColor=Color.FromArgb(231,248,255);
            input.PlaceholderText="请输入"+label;input.Width=184;
            input.Location=new Point(65,(host.Height-input.PreferredHeight)/2);
            input.GotFocus+=(_,_)=>host.Invalidate();input.LostFocus+=(_,_)=>host.Invalidate();
            input.KeyDown+=(_,e)=>{
                if(e.KeyCode!=Keys.Enter)return;
                e.SuppressKeyPress=true;
                if(input==launchAccount)launchPassword.Focus();
                else if(_startButton.Enabled&&_startButton.Visible)OnStartClick(this,EventArgs.Empty);
            };
            host.Controls.AddRange([caption,input]);_loginCard.Controls.Add(host);host.BringToFront();
        }
        Field(launchAccount,"账号",30,0);Field(launchPassword,"密码",304,1);
    }

    private async void OnStartClick(object? sender, EventArgs e)

    {
        var feedback = new LaunchStatus();

        if (_busyCts is not null) return;

        using var cts = new CancellationTokenSource();

        _busyCts = cts;

        if(!CheckLogin()){_busyCts=null;return;}
        var enteredAccount=launchAccount.Text.Trim();
        var enteredPassword=launchPassword.Text;
        var pulse=new LaunchPulse(this,()=>feedback.Step switch {
            LaunchStep.Check=>"正在检查游戏文件", LaunchStep.Realm=>"正在连接区服",
            LaunchStep.Credentials=>"正在验证账号",LaunchStep.Cache=>"正在准备启动组件",
            LaunchStep.Resources=>"正在准备游戏资源",LaunchStep.Process=>"正在启动游戏",
            LaunchStep.Login=>"正在登录游戏",LaunchStep.Profile=>"正在加载角色配置",
            LaunchStep.Window=>"正在等待游戏画面",_=>"正在准备游戏环境"
        });
        SetBusy(true);
        pulse.Pause(false);

        try

        {

            GameInstanceLimit.Default.EnsureCanStart();

            if (_serverBox.SelectedItem is not GameServer server)

                throw new InvalidOperationException("请先加载列表并选择区服。");



            if (string.IsNullOrWhiteSpace(_settings.ClientRoot))

                throw new InvalidOperationException("没找到客户端，请将登录器放到游戏客户端根目录。");



            _settings.ClientRoot = Path.GetFullPath(_settings.ClientRoot.Trim());

            _settings.Validate();

            if (ReleaseConfiguration.RequiresSwvenCpp) ClientRootDirectory.Require(_settings.ClientRoot);
            if (ReleaseConfiguration.RequiresSwvenCpp && !await SwvenCppAdapter.IsSupportedAsync(_settings.ClientRoot, cts.Token))

                throw new InvalidOperationException("游戏主程序或发行签名不匹配，请先点击开始更新。\n检测目录：" + _settings.ClientRoot);

            if (!await VcRuntime.EnsureAsync(this, AppendLog, cts.Token))
            {
                _statusLabel.Text = "请完成运行库安装并重启电脑后再登录。";
                return;
            }
            GameLauncher.ValidateClient(_settings.ClientRoot);

            await CheckUpdatesAsync(cts.Token);

            if (!_updateReady)

                throw new InvalidOperationException("客户端需要更新，请先完成更新再进入游戏。");



            // 库存客户端：登录器固定区服并同步 IP.ini；账号密码在游戏内输入

            

            AppendLog("正在启动游戏…");

            // The exact new client needs a single, long-lived account + bridge session.

            // Branch before legacy IP.ini synchronisation and before the old ticket login.

            if (await SwvenCppAdapter.IsSupportedAsync(_settings.ClientRoot, cts.Token))

            {

                feedback.Step=LaunchStep.Realm;
                var endpoint=ResolveAccountServer();
                try {
                    var adapter=await SwvenCppAdapter.StartAsync(_settings.ClientRoot,endpoint,server,
                        enteredAccount,enteredPassword,AppendLog,cts.Token,ResolveLink("客服中心")??"",ResolveLink("游戏充值")??"",feedback);
                    feedback.Step=LaunchStep.Window;
                    var running=TrackGame(adapter.Adapter,false);
                    pulse.Attach(adapter.Output,running.MonitorTask);
                    RememberAccount(enteredAccount);
                    launchPassword.Clear();enteredPassword="";
                    await WaitForWindowAsync(running,adapter.Output,cts.Token,pulse);
                } catch(RealmLoginRejectedException){
                    pulse.Dispose();launchPassword.Clear();
                    _titleLabel.Text="账号或密码错误，请重新输入";
                    _statusLabel.Text="请核对账号和密码后再次点击进入游戏";
                }
                return;
            }

            if (_list?.Servers is { Count: > 0 } all)

            {

                ClientIpConfig.SyncLocalTrackFromServers(

                    _settings.ClientRoot, new[] { server }, AppendLog, _settings.DocumentsGameFolder);

            }



            var launchMode = GameLauncher.ResolveMode(_settings);

            var ticket = "";

            var account = "";

            var password = "";

            if (launchMode == "SwvenHook")

            {

                account=enteredAccount;
                password=enteredPassword;
                await using var session = new AccountSession(AppendLog);

                ticket = await session.LoginAndGetTicketAsync(

                    ResolveAccountServer(),

                    server,

                    account,

                    password,

                    _settings.PromotionUuid,

                    TimeSpan.FromSeconds(_settings.NetworkTimeoutSeconds),

                    cts.Token).ConfigureAwait(true);

            }



            var process = await new GameLauncher(AppendLog).StartAsync(

                _settings, server, account, ticket, cts.Token,

                invitationCode: "", launchKey: ReleaseConfiguration.ClientKey, password);

            TrackGame(process);
            RememberAccount(enteredAccount);launchPassword.Clear();

        }

        catch (OperationCanceledException)

        {

            AppendLog("启动已取消或超时。");

        }

        catch (Exception ex)

        {
            pulse.Dispose();

            if (!_closing && !IsDisposed)
            {
                _titleLabel.Text = "本次启动未完成";
                _statusLabel.Text = "请按提示处理，或将反馈编号发给客服。";
                MessageBox.Show(this, feedback.Explain(ex), "启动失败", MessageBoxButtons.OK, MessageBoxIcon.Exclamation);
            }

        }

        finally

        {

            if(!pulse.Attached&&!pulse.IsDisposed)pulse.Dispose();
            _busyCts = null;

            if (!_closing) SetBusy(false);

        }

    }



    private RunningGame TrackGame(Process process, bool minimize = true)

    {

        var game = new RunningGame(process);

        _games.Add(game);

        game.MonitorTask = MonitorGameAsync(game);

        if (minimize) WindowState = FormWindowState.Minimized;
        return game;
    }

    private static (long Window, bool Responding, bool Ended, string? ExitCode) LastWindowSample(string path)
    {
        try
        {
            using var input = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);
            if (input.Length > 2_097_152) return default;
            using var reader = new StreamReader(input);
            string? last = null;
            while (reader.ReadLine() is string line) if (line.Length != 0) last = line;
            if (last is null) return default;
            using var doc = System.Text.Json.JsonDocument.Parse(last);
            var row = doc.RootElement;
            if (row.ValueKind != System.Text.Json.JsonValueKind.Object) return default;
            if (row.TryGetProperty("end", out _))
            {
                if (row.TryGetProperty("reason", out var reason) && reason.ValueKind == System.Text.Json.JsonValueKind.String && reason.GetString() == "child exited")
                {
                    var code = row.TryGetProperty("exitCode", out var ec) && ec.ValueKind == System.Text.Json.JsonValueKind.String ? ec.GetString() : null;
                    return (0, false, true, code != null && System.Text.RegularExpressions.Regex.IsMatch(code, @"\A0x[0-9a-fA-F]{8}\z") ? code : "未记录");
                }
                return (0, false, true, null);
            }
            if (!row.TryGetProperty("window", out var h) || h.ValueKind != System.Text.Json.JsonValueKind.Number || !h.TryGetInt64(out long handle)) return default;
            return (handle, row.TryGetProperty("responsive", out var r) && r.ValueKind == System.Text.Json.JsonValueKind.True, false, null);
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or System.Text.Json.JsonException)
        { return default; } // The writer may be between two writes.
    }

    private static string StartupNotice(string? code, bool monitorEnded, bool windowSeen, int seconds)
    {
        if (code == null && !monitorEnded) return "游戏仍在加载，请稍候，避免重复启动。";
        string stage = windowSeen ? "窗口初始化" : "等待窗口";
        string value = code != null && System.Text.RegularExpressions.Regex.IsMatch(code, @"\A0x[0-9a-fA-F]{8}\z")
            ? code[2..].ToUpperInvariant() : "未知";
        string hint = value switch
        {
            "00000000" => "游戏已关闭。若是主动关闭，无需处理。",
            "C0000135" or "C0000139" or "C000007B" => "游戏组件加载失败，请检查客户端完整性和运行库。",
            "00000003" => "游戏初始化中断，请先检查客户端文件是否完整、目录是否可写。",
            "未知" => "启动监控已结束，请先确认游戏窗口是否仍在加载。",
            _ => "游戏启动中断，请勿连续启动。"
        };
        return $"{hint}\r\n如仍无法进入，请截图发给客服。\r\n{DateTime.Now:yyyy-MM-dd HH:mm:ss} · {stage} · {seconds}秒 · {value}";
    }

    private async Task WaitForWindowAsync(RunningGame game, string output, CancellationToken ct, LaunchPulse pulse)
    {
        var path = Path.Combine(output, "startup-transition.jsonl");
        var timer = Stopwatch.StartNew();
        _titleLabel.Text = "账号已验证，等待游戏窗口…";
        bool windowSeen = false;
        long previous = 0;
        int next = 10;
        while (!_closing && !ct.IsCancellationRequested && timer.Elapsed.TotalSeconds < 92)
        {
            var sample = LastWindowSample(path);
            if (game.MonitorTask.IsCompleted || sample.Ended) break;
            windowSeen |= sample.Window != 0;
            if (sample.Responding && sample.Window != 0 && previous == sample.Window)
            {
                _titleLabel.Text = "游戏窗口已响应";
                AppendLog("检测到可响应的游戏窗口。");
                // The per-session logo event controls minimization.
                return;
            }
            previous = sample.Responding ? sample.Window : 0;
            if (timer.Elapsed.TotalSeconds >= next)
            {
                _titleLabel.Text = sample.Window == 0 ? $"正在等待游戏窗口（{next} 秒）" : $"游戏窗口正在加载（{next} 秒）";
                AppendLog(_titleLabel.Text + "，请勿重复启动。");
                next += 10;
            }
            await Task.WhenAny(game.MonitorTask, Task.Delay(1000, ct));
        }
        if (_closing || IsDisposed || ct.IsCancellationRequested) return;
        if(!pulse.IsDisposed)pulse.Dispose();
        string? exitCode = LastWindowSample(path).ExitCode;
        string reason = StartupNotice(exitCode, game.MonitorTask.IsCompleted, windowSeen, (int)timer.Elapsed.TotalSeconds);
        _titleLabel.Text = "暂未进入游戏";
        _statusLabel.Text = "请按提示操作。";
        if (WindowState == FormWindowState.Minimized) WindowState = FormWindowState.Normal;
        MessageBox.Show(this, reason,
            "启动状态", MessageBoxButtons.OK, MessageBoxIcon.Information);
    }

    private async Task MonitorGameAsync(RunningGame game)

    {

        try

        {

            await game.Process.WaitForExitAsync(game.Lifetime.Token);

            AppendLog($"启动进程 PID={game.Process.Id} 已退出，退出码 {game.Process.ExitCode}。");

        }

        catch (OperationCanceledException) { }

        catch (Exception ex) { AppendLog("游戏状态监控结束：" + ex.Message); }

        finally

        {

            _games.Remove(game);

            game.Process.Dispose();

            game.Lifetime.Dispose();

        }

    }



    private void SetBusy(bool busy)

    {
        launchAccount.ReadOnly=busy;launchPassword.ReadOnly=busy;

        foreach (Control c in new Control[] { _serverBox, _refreshButton, _startButton, _registerButton })

            c.Enabled = !busy;

        UpdatePrimaryButtons(busy);

        UseWaitCursor = busy;

    }



    private void UpdatePrimaryButtons(bool busy)

    {

        _startButton.Visible = _updateReady && !busy;

        _startButton.Enabled = _updateReady && !busy;

        _updateButton.Visible = !_updateReady && !busy;

        _updateButton.Enabled = !busy;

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



        // Only fixed player-facing text may reach the status bar.
        var status = message switch
        {
            "正在加载区服列表 …" or "客户端校验通过。" or "正在取消当前操作，结束后可关闭窗口。" or
            "启动已取消或超时。" or "请先退出所有游戏窗口再更新。" or "开始下载客户端更新 …" or
            "客户端更新完成，可以进入游戏。" or "已暂缓安装，本次未启动游戏。" or
            "正在校验并打开微软安装程序，请按提示操作。" or "列表加载已取消或超时。" or
            "更新已取消或网络连接超时，原文件保持完整。" => message,
            _ when message.StartsWith("列表加载失败") => "区服列表加载失败，请检查网络后刷新。",
            _ when message.StartsWith("校验失败") => "客户端校验失败，请重试或联系客服。",
            _ when message.StartsWith("正在启动游戏") => "正在准备游戏…",
            _ when message.StartsWith("已加载 ") => "请选择区服。",
            _ when message.StartsWith("无法打开链接") => "网页打开失败，请稍后重试。",
            _ => null
        };
        if (status != null) _statusLabel.Text = status;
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

            && MessageBox.Show(this, "游戏仍在运行。关闭登录器不影响游戏，是否关闭？",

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



    private Task CheckUpdatesAsync(CancellationToken ct)
    {
        ct.ThrowIfCancellationRequested();
        _updateReady = _cloudReady && _list is not null && _serverBox.SelectedItem is GameServer &&
            ClientRootDirectory.MissingFiles(_settings.ClientRoot).Length==0;
        _progress.Value = _updateReady ? 100 : 0;
        _percentLabel.Text = _updateReady ? "100%" : "0%";
        _bytesLabel.Text = _updateReady ? "客户端文件校验完成" : "等待更新";
        _titleLabel.Text = _updateReady ? "客户端已是最新，可进入游戏" : "请点击开始更新";
        _statusLabel.Text = _updateReady ? "客户端校验通过。" : "请选择区服，然后点击开始更新。";
        return Task.CompletedTask;
    }

    private async void OnUpdateClick(object? sender, EventArgs e)
    {
        if (_busyCts is not null) return;
        _updating=true;
        try { await RefreshListAsync(); }
        finally { _updating=false; }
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

        _titleLabel.Text = p.FileName.Length == 0 ? phase : $"{phase} ({p.FileIndex}/{p.FileCount})";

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



    private static bool IsLoopbackProbeHost(string host)

    {

        if (string.IsNullOrWhiteSpace(host))

            return false;

        host = host.Trim();

        if (host.Equals("localhost", StringComparison.OrdinalIgnoreCase))

            return true;

        return System.Net.IPAddress.TryParse(host, out var ip) && System.Net.IPAddress.IsLoopback(ip);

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

                var online = false;

                try

                {

                    var probe = ServerStatusProbe.GetEndpoint(endpoint);

                    // 本地环回不做 8701 TCP 探活：空连会在游戏服刷「客户端主动断开」且与真实进门无关

                    if (IsLoopbackProbeHost(probe.Host))

                    {

                        online = true;

                    }

                    else

                    {

                        using var linked = CancellationTokenSource.CreateLinkedTokenSource(ct);

                        linked.CancelAfter(TimeSpan.FromSeconds(2));

                        using var tcp = new TcpClient();

                        await tcp.ConnectAsync(probe.Host, probe.Port, linked.Token);

                        online = true;

                    }

                }

                catch (Exception ex) when (ex is SocketException or OperationCanceledException or IOException or ArgumentOutOfRangeException)

                {

                }

                finally { gate.Release(); }



                if (!_closing && !IsDisposed && ReferenceEquals(snapshot, _list))

                {

                    _online[endpoint.ToString()] = online;

                    _serverBox.Invalidate();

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



        var timer = new System.Windows.Forms.Timer { Interval = 40 };
        timer.Tick += (_, _) =>
        {
            float scale = ClientSize.Height / 650f;
            Invalidate(new Rectangle(0, 0, (int)Math.Ceiling(ClientSize.Width * 338d / 1236), ClientSize.Height), false);
            Invalidate(Rectangle.Ceiling(new RectangleF(343 * ClientSize.Width / 1236f,101*scale,865*ClientSize.Width/1236f,12*scale)),false);
        };
        void Animate()
        {
            if (Visible && WindowState != FormWindowState.Minimized && SystemInformation.IsMenuAnimationEnabled) timer.Start();
            else timer.Stop();
        }
        Resize += (_, _) => Animate();
        VisibleChanged += (_, _) => Animate();
        Disposed += (_, _) => { timer.Dispose(); _scene?.Dispose(); };
        Animate();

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

        (_scene ??= new AstralScene()).Paint(e.Graphics, ClientSize, Environment.TickCount64 / 1000d);
    }

    private AstralScene? _scene;

    private void BuildUi()

    {

        SuspendLayout();

        AutoScaleDimensions = new SizeF(96f, 96f);

        AutoScaleMode = AutoScaleMode.Dpi;

        BackColor = UiTheme.Panel;

        ClientSize = new Size(1236, 650);

        Font = new Font(UiTheme.FontName, 10f);

        FormBorderStyle = FormBorderStyle.None;

        MaximizeBox = false;

        ShowIcon = true;

        ShowInTaskbar = true;

        StartPosition = FormStartPosition.CenterScreen;

        DoubleBuffered = true;

        Icon = LoadWindowIcon();



        _loginCard = new SkinCard { Location = new Point(343, 401), Size = new Size(865, 224), BackColor = UiTheme.Panel };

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

            TabIndex = 0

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



        _registerButton = new SkinButton { Text = "注册账号", Location = new Point(508, 8), Size = new Size(102, 34), TabIndex = 1 };

        _registerButton.Click += OnRegisterClick;

        _refreshButton = new SkinButton { Text = "刷新区服", Location = new Point(620, 8), Size = new Size(110, 34), TabIndex = 2 };

        _refreshButton.Click += async (_, _) => await RefreshListAsync();





        _startButton = new SkinButton

        {

            Text = "进入游戏", Location = new Point(545, 105), Size = new Size(287, 59),

            TabIndex = 3, Primary = true, AccessibleName = "进入游戏（64 位）"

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



        var minimize = new SkinButton

        {

            WindowGlyph = WindowButtonGlyph.Minimize, Location = new Point(1124, 37), Size = new Size(36, 36),

            AccessibleName = "最小化", TabIndex = 8

        };

        minimize.Click += (_, _) => WindowState = FormWindowState.Minimized;

        var close = new SkinButton

        {

            WindowGlyph = WindowButtonGlyph.Close, Location = new Point(1168, 37), Size = new Size(36, 36),

            AccessibleName = "关闭", TabIndex = 9

        };

        close.Click += (_, _) => Close();



        _titleLabel = UiTheme.MakeLabel("正在检查客户端更新 …", 10f, UiTheme.Accent, new Rectangle(30, 101, 466, 23));

        var serverLabel = UiTheme.MakeLabel("当前服务器：", 9f, UiTheme.Text, new Rectangle(30, 15, 90, 24));

        InstallLoginFields();

        var modeLabel = UiTheme.MakeLabel("●  登录器 V" + typeof(MainForm).Assembly.GetName().Version!.ToString(3), 9f, UiTheme.Accent, new Rectangle(612, 52, 180, 22));

        _statusLabel = UiTheme.MakeLabel("准备加载区服列表 …", 9f, UiTheme.Accent, new Rectangle(30, 190, 690, 22));
        _statusLabel.AutoEllipsis=true;
        _statusLabel.UseMnemonic=false;

        var separator = new Panel { Location = new Point(30, 85), Size = new Size(802, 1), BackColor = UiTheme.Border };



        _progress = new SkinProgressBar { Location = new Point(30, 129), Size = new Size(466, 20) };

        _percentLabel = UiTheme.MakeLabel("0%", 9f, UiTheme.Accent, new Rectangle(30, 158, 80, 22));

        _bytesLabel = UiTheme.MakeLabel("等待检查更新", 9f, UiTheme.Accent, new Rectangle(120, 158, 200, 22));

        _speedLabel = UiTheme.MakeLabel("", 9f, UiTheme.Accent, new Rectangle(330, 158, 166, 22));

        _speedLabel.TextAlign = ContentAlignment.TopRight;



        var logo = new PictureBox

        {

            Location = new Point(342, 17), Size = new Size(192, 76),

            BackColor = Color.Transparent, SizeMode = PictureBoxSizeMode.Zoom, TabStop = false

        };

        try { logo.Image = UiTheme.Asset("logo.png"); } catch { }

        logo.MouseDown += BeginDrag;



        _loginCard.Controls.AddRange([

            _titleLabel, _registerButton,

            _startButton, _cancelButton, _updateButton, serverLabel, _serverBox, modeLabel,

            _refreshButton, _statusLabel, separator, _progress, _percentLabel, _bytesLabel, _speedLabel

        ]);



        var focusCard = new SkinCard { Location = new Point(343, 114), Size = new Size(390, 273) };

        _focusContent = new ContentView { Location = new Point(14, 44), Size = new Size(362, 211) };

        focusCard.Controls.Add(_focusContent);

        focusCard.Controls.Add(UiTheme.MakeLabel("焦点", 11f, UiTheme.Accent, new Rectangle(14, 12, 336, 24), FontStyle.Bold));



        var newsCard = new SkinCard { Location = new Point(743, 114), Size = new Size(465, 273) };

        _newsContent = new ContentView { Location = new Point(14, 52), Size = new Size(437, 205) };

        var tabActivity = MakeTab("活动", new Point(14, 10));

        var tabNotice = MakeTab("通告", new Point(90, 10));

        var tabAnnounce = MakeTab("公告", new Point(166, 10));

        var more = new SkinButton { Text = "更多", Location = new Point(350, 10), Size = new Size(96, 28) };

        more.Click += (_, _) => OpenExternal(ResolveLink("更多"));

        newsCard.Controls.AddRange([_newsContent, tabActivity, tabNotice, tabAnnounce, more]);



        string[] linkNames = ["游戏官网", "游戏充值", "客服中心", "资料站", "客户端更新FAQ"];

        int[] linkXs = [543, 637, 731, 825, 903];

        int[] linkWidths = [92, 92, 92, 76, 207];

        for (var i = 0; i < linkNames.Length; i++)

        {

            _links[i] = new LinkLabel

            {

                Location = new Point(linkXs[i], 48),

                Size = new Size(linkWidths[i], 25),

                Text = linkNames[i],

                Tag = linkNames[i],

                BackColor = Color.Transparent,

                LinkColor = UiTheme.Text,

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



    internal static string PlayerServerName(string name) =>
        string.IsNullOrWhiteSpace(name) || System.Text.RegularExpressions.Regex.IsMatch(name,
            @"(?:\d{1,3}\.){3}\d{1,3}|:|[a-zA-Z0-9-]+\.[a-zA-Z]") ? "游戏区服" : name;

    private void OnDrawServer(object? sender, DrawItemEventArgs e)

    {

        if (e.Index < 0 || _serverBox.Items[e.Index] is not GameServer server) return;

        var selected = (e.State & DrawItemState.Selected) != 0;

        using var areaFill = new SolidBrush(selected ? UiTheme.Accent : UiTheme.Field);
        e.Graphics.FillRectangle(areaFill,e.Bounds);

        using var font = new Font(UiTheme.FontName, 9f, FontStyle.Bold);

        var rect = Rectangle.Inflate(e.Bounds, -9, 0);

        var flags = TextFormatFlags.EndEllipsis | TextFormatFlags.SingleLine | TextFormatFlags.VerticalCenter | TextFormatFlags.NoPadding;

        var nameBounds = new Rectangle(rect.X, rect.Y, Math.Max(1, rect.Width - 70), rect.Height);

        TextRenderer.DrawText(e.Graphics, PlayerServerName(server.DisplayName), font, nameBounds,

            selected ? Color.FromArgb(65, 43, 19) : UiTheme.Text, flags);

        var nameWidth = Math.Min(nameBounds.Width,

            TextRenderer.MeasureText(e.Graphics, PlayerServerName(server.DisplayName), font, new Size(int.MaxValue, rect.Height),

                TextFormatFlags.SingleLine | TextFormatFlags.NoPadding).Width);

        var state = _online.GetValueOrDefault(server.Endpoint.ToString());

        var text = state switch { true => "正常", false => "未连通", null => "检测中" };

        var color = state switch

        {

            true => Color.FromArgb(45, 175, 75),

            false => Color.FromArgb(235, 65, 65),

            _ => UiTheme.Muted

        };

        TextRenderer.DrawText(e.Graphics, text, font, new Rectangle(rect.X + nameWidth + 14, rect.Y, 60, rect.Height), color, flags);

        if ((e.State & DrawItemState.Focus) != 0)

            e.DrawFocusRectangle();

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

            using var dlg = new RegisterDialog(ResolveAccountServer(), server, _settings);

            if (dlg.ShowDialog(this) == DialogResult.OK)

            {

                AppendLog($"账号「{dlg.CreatedAccount}」注册成功，请点击进入游戏并在登录器中输入账号密码。");

                MessageBox.Show(this,

                    $"账号「{dlg.CreatedAccount}」已注册成功。\n请点击「进入游戏」，在登录器弹出的窗口中输入账号密码。",

                    "注册成功", MessageBoxButtons.OK, MessageBoxIcon.Information);

            }

        }

        catch (Exception)

        {

            MessageBox.Show(this, "请刷新区服后重试。", "无法打开注册窗口");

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



    /// <summary>优先用列表里的 AccountSrvHost，否则用设置/编译默认账号服。</summary>

    private ServerEndpoint ResolveAccountServer()

    {

        if (!string.IsNullOrWhiteSpace(_list?.AccountServer))

            return ServerEndpoint.Parse(_list.AccountServer!);

        return ServerEndpoint.Parse(_settings.AccountServer);

    }

}


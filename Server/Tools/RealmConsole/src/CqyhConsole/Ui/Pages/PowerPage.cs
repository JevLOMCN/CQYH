using CqyhConsole.Core;

namespace CqyhConsole.Ui.Pages;

public sealed class PowerPage : PageBase
{
    readonly Label title;
    readonly Label badState;
    readonly Button start, stop, restart, killAccount, killZone;
    readonly CheckBox cutDisplay = new() { Text = "显示怪物切割伤害", AutoSize = true, Font = Theme.Body, ForeColor = Theme.Ink };
    readonly Label cutStatus = new() { AutoSize = true, Font = Theme.Body, ForeColor = Theme.Muted };
    readonly Panel logHead;
    readonly Label logName, logSub;
    readonly RichTextBox log;
    bool stoppingAccount;
    bool stoppingZone,emergencyRequested;

    public PowerPage(ConsoleApp app) : base(app)
    {
        Add(Theme.Hint("开关只作用于当前区服。启动和停止都调用运行目录里的 ws_runtime.py，和「启动WS服务端.cmd」「关闭WS服务端.cmd」走同一条路。" +
                       "启动后要在下面的日志里看到 READY，或 Game 日志出现 all servers are ready，才算真正开好，不能只看端口。"));

        var ep = EndpointConfig.Load(App.Settings);
        var bind = EndpointConfig.BindabilityHint(ep.PublicIp);
        var hasFallback = AccountServerFallback.SupportsAnyFallback(App.Settings.RuntimeRoot);
        var accountRuntime = AccountServerRuntime.Inspect(App.Settings.RuntimeRoot);
        var runtimeHint = accountRuntime.Runnable
            ? (accountRuntime.Kind == AccountServerRuntime.Kind.SelfContained
                ? " 账号服为自包含发布（" + FormatTfm(accountRuntime) + "），无需另装系统 .NET Runtime。"
                : " 账号服依赖本机已安装的 .NET Runtime（" + FormatTfm(accountRuntime) + "）。")
            : " 账号服当前无法启动（缺 Runtime / 错误的框架依赖包）。点「启动本区」可一键部署自包含包或打开下载页。";
        Add(Theme.Warn("启服前请确认对外入口：" + ep.PublicIp + ":" + ep.WsPort +
                       "（账号端口 " + ep.AccountPort + "）。不对就点顶部「目录与入口」修改。" +
                       runtimeHint +
                       (bind == null
                           ? ""
                           : hasFallback
                               ? " 入口 IP 本机不可绑定，但账号服已具备 0.0.0.0 回退，可直接启动。"
                               : " 注意：" + AccountServerFallback.CompactBindHint(ep.PublicIp) +
                                 " 点「启动本区」时可一键部署支持公网入口的账号服。")));

        badState = Add(Theme.Warn(""));
        badState.Visible = false;

        var (card, body) = MakeCard("");
        title = (Label)body.Controls[0];
        body.Controls.Add(new Label
        {
            Text = "账号服 WsAccountServer → MySQL → CertServer → NameServer → Guard → Manage · DB · Balance · Login · Gate · Game",
            AutoSize = true, Font = Theme.Body, ForeColor = Theme.Ink, Margin = new Padding(0, 0, 0, 10),
        });
        start = Theme.Ok("启动本区");
        stop = Theme.Danger("正常停止");
        restart = Theme.Ghost("重启本区");
        killAccount = Theme.Danger("强制结束本区账号服");
        killZone = Theme.Danger("强制关闭本区");
        body.Controls.Add(ButtonRow(start, stop, restart, killAccount, killZone));
        var siege = Theme.Ghost("临时攻城");
        siege.Click += (_,_) => {
            try { using var dialog = new SiegeForm(App.Settings.RuntimeRoot); dialog.ShowDialog(this); }
            catch (Exception e) { MessageBox.Show(this,e.Message,"临时攻城",MessageBoxButtons.OK,MessageBoxIcon.Warning); }
        };
        body.Controls.Add(ButtonRow(siege, cutDisplay, cutStatus));
        cutDisplay.Click += (_, _) => ChangeCutDisplay();
        ReadCutDisplay();
        body.Controls.Add(new Label
        {
            Text = "正常停止经 Guard 保存再退出，最后关账号服和 MySQL。启动失败若账号服僵尸占端口，用「强制结束本区账号服」。清档前必须先正常停区。",
            AutoSize = true, ForeColor = Theme.Muted, Font = Theme.Body, Margin = new Padding(0, 8, 0, 0), MaximumSize = new Size(1000, 0),
        });
        Add(card);

        var logPanel = new Panel { BackColor = Theme.LogBack, Margin = new Padding(0, 4, 0, 0) };
        logHead = new Panel { Dock = DockStyle.Top, Height = 78, Padding = new Padding(16, 10, 16, 8) };
        var k = new Label { Text = "当前运行日志", ForeColor = Color.FromArgb(0xd8, 0xcf, 0xc2), Font = Theme.Small, AutoSize = true, Location = new Point(16, 8) };
        logName = new Label { ForeColor = Color.White, Font = Theme.BannerName, AutoSize = true, Location = new Point(13, 24) };
        logSub = new Label { ForeColor = Color.FromArgb(0xe8, 0xdf, 0xd2), Font = Theme.Small, AutoSize = true, Location = new Point(16, 58) };
        logHead.Controls.AddRange(new Control[] { k, logName, logSub });
        logHead.Height = 82;
        log = new RichTextBox
        {
            Dock = DockStyle.Fill,
            ReadOnly = true,
            BorderStyle = BorderStyle.None,
            BackColor = Theme.LogBack,
            ForeColor = Theme.LogText,
            Font = Theme.Mono,
            WordWrap = true,
            DetectUrls = false,
        };
        var logPad = new Panel { Dock = DockStyle.Fill, Padding = new Padding(14, 10, 10, 10), BackColor = Theme.LogBack };
        logPad.Controls.Add(log);
        logPanel.Controls.Add(logPad);
        logPanel.Controls.Add(logHead);
        var host = Add(logPanel, fill: true);
        host.MinimumSize = new Size(0, 240);

        foreach (var line in App.RunLog) log.AppendText(line + Environment.NewLine);
        if (App.RunLog.Count == 0) log.AppendText("还没有本次开关日志。点「启动本区」或「正常停止」后，过程写在这里。" + Environment.NewLine);

        start.Click += async (_, _) => await Run("启动", LifecycleAction.Start);
        stop.Click += async (_, _) => await Run("正常停止", LifecycleAction.Stop);
        restart.Click += async (_, _) => await Restart();
        killAccount.Click += async (_, _) => await ForceKillAccount();
        killZone.Click += async (_, _) => await ForceKillZone();
        App.RunLogAppended += OnRunLine;
        Disposed += (_, _) => App.RunLogAppended -= OnRunLine;
    }

    void OnRunLine(string line)
    {
        if (IsDisposed) return;
        if (InvokeRequired) { BeginInvoke(() => OnRunLine(line)); return; }
        if (App.RunLog.Count == 1) log.Clear();
        log.AppendText(line + Environment.NewLine);
        log.SelectionStart = log.TextLength;
        log.ScrollToCaret();
    }

    string DisplayPath => Path.Combine(App.Settings.SettingDir, "ws_monster_cut_display.txt");

    void ReadCutDisplay()
    {
        try
        {
            string value = File.Exists(DisplayPath) ? File.ReadAllText(DisplayPath).Trim() : "";
            cutDisplay.Enabled = value is "0" or "1";
            cutDisplay.Checked = value == "1";
            cutStatus.Text = cutDisplay.Enabled
                ? "仅影响本区伤害文字，约 2 秒生效。切割点数和伤害保持不变。"
                : "本区未配置切割显示。";
        }
        catch (Exception ex)
        {
            cutDisplay.Enabled = false;
            cutStatus.Text = "读取显示设置失败 " + ex.Message;
        }
    }

    void ChangeCutDisplay()
    {
        try
        {
            var path = DisplayPath;
            var value = cutDisplay.Checked ? "1" : "0";
            if (File.ReadAllText(path).Trim() is not ("0" or "1"))
                throw new InvalidDataException("切割显示配置格式错误");
            File.WriteAllText(path, value + Environment.NewLine, System.Text.Encoding.ASCII);
            App.AppendRun(value == "1" ? "本区已开启怪物切割伤害显示" : "本区已关闭怪物切割伤害显示");
        }
        catch (Exception ex) { App.AppendRun("写入切割显示设置失败 " + ex.Message); }
        ReadCutDisplay();
    }

    public override void Bind(RuntimeSnapshot s)
    {
        ReadCutDisplay();
        bool busy = App.Runner.Busy || stoppingZone;
        killZone.Enabled=!stoppingZone;
        title.Text = s.AreaName + " 要启动的服务";
        start.Enabled = !busy && s.Phase == ZonePhase.Stop && s.Error == null;
        stop.Enabled = !busy && s.Phase != ZonePhase.Stop && s.Error == null;
        restart.Enabled = !busy && s.Phase == ZonePhase.Run;
        var accountStuck = AccountServerProcessManager.NeedsForceStop(App.Settings);
        killAccount.Enabled = !stoppingAccount && (!busy || accountStuck);
        logHead.BackColor = Theme.PhaseColor(s.Phase);
        logName.Text = s.AreaName;
        logSub.Text = App.Settings.RuntimeRoot + " · " + (busy
            ? "正在执行 " + (App.Runner.Current switch
            {
                LifecycleAction.Start => "启动",
                LifecycleAction.StartDb => "启动数据库",
                _ => "停止",
            })
            : s.PhaseDetail);

        if (s.Phase == ZonePhase.Bad && !busy)
        {
            badState.Text = "检测到" + s.PhaseDetail + "。优先点「正常停止」让 Guard 收尾；若账号服启动失败占着 8011/8012/职业端口，用「强制结束本区账号服」。" +
                            "启服日志还在跑时也可强制结束账号服（不会自动取消正在执行的 ws_runtime）。";
            badState.Visible = true;
        }
        else badState.Visible = false;
    }

    async Task Run(string label, LifecycleAction action)
    {
        if(stoppingZone)return;
        emergencyRequested=false;
        if (!await EnsureReadyAsync(label)) return;
        var s = App.Snapshot;
        var name = s?.AreaName ?? "本区";
        string question = action == LifecycleAction.Start
            ? "启动 " + name + "？\n\n首次加载游戏世界可能要几分钟，期间不要关闭本工具。"
            : "正常停止 " + name + "？\n\n会经 Guard 保存后退出，并会用 root 关闭本区 MySQL（含「数据库」页刚启动的库）。" +
              "在线玩家会断开。期间不要关闭本工具。";
        if (MessageBox.Show(this, question, label + "确认", MessageBoxButtons.YesNo, MessageBoxIcon.Question, MessageBoxDefaultButton.Button2) != DialogResult.Yes)
            return;
        if (action == LifecycleAction.Start
            && App.Snapshot?.Phase == ZonePhase.Stop
            && AccountServerProcessManager.NeedsForceStop(App.Settings))
        {
            App.AppendRun("检测到停区状态下账号端口仍被占用，自动静默清理残留账号服…");
            await SilentForceKillAccount();
        }
        await Execute(label, action);
    }

    async Task Restart()
    {
        if(stoppingZone)return;
        emergencyRequested=false;
        if (!await EnsureReadyAsync("重启")) return;
        var name = App.Snapshot?.AreaName ?? "本区";
        if (MessageBox.Show(this, "重启 " + name + "？\n\n先经 Guard 正常停止并保存，成功后再启动。停止失败就不会继续启动。",
                "重启确认", MessageBoxButtons.YesNo, MessageBoxIcon.Question, MessageBoxDefaultButton.Button2) != DialogResult.Yes)
            return;
        if (await Execute("正常停止", LifecycleAction.Stop))
            await Execute("启动", LifecycleAction.Start);
    }

    async Task<bool> EnsureReadyAsync(string label)
    {
        var problem = App.Runner.CheckReady(label == "正常停止" ? LifecycleAction.Stop : LifecycleAction.Start);
        if (problem == null) return true;

        var ep = EndpointConfig.Load(App.Settings);
        var runtimeBlock = AccountServerRuntime.MissingRuntimeBlockReason(App.Settings.RuntimeRoot);
        if (runtimeBlock != null && problem.Contains(runtimeBlock, StringComparison.Ordinal))
        {
            var choice = MessageBox.Show(
                this,
                AccountServerRuntime.DeployPromptBody(App.Settings.RuntimeRoot),
                "账号服缺少可用 .NET 运行时",
                MessageBoxButtons.YesNoCancel,
                MessageBoxIcon.Warning,
                MessageBoxDefaultButton.Button1);
            if (choice == DialogResult.Cancel) return false;
            if (choice == DialogResult.Yes)
            {
                App.AppendRun("开始一键部署/确认自包含账号服…");
                var (ok, message) = await Task.Run(() => AccountServerFallback.DeployToRuntime(App.Settings));
                App.AppendRun(message.Replace("\n", " | "));
                MessageBox.Show(this, message, ok ? "账号服已就绪" : "部署失败",
                    MessageBoxButtons.OK, ok ? MessageBoxIcon.Information : MessageBoxIcon.Error);
                if (!ok)
                {
                    if (MessageBox.Show(this, AccountServerRuntime.InstallPromptBody(App.Settings.RuntimeRoot),
                            "打开 .NET 下载页？", MessageBoxButtons.YesNo, MessageBoxIcon.Question) == DialogResult.Yes)
                    {
                        if (!AccountServerRuntime.TryOpenDotNetInstallPage())
                            MessageBox.Show(this,
                                "无法打开浏览器。请手动安装 .NET Runtime (x64)：\n" + AccountServerRuntime.DotNetDownloadUrl,
                                "安装提示", MessageBoxButtons.OK, MessageBoxIcon.Information);
                    }
                    return false;
                }

                problem = App.Runner.CheckReady(LifecycleAction.Start);
                if (problem == null) return true;
            }
            else
            {
                if (!AccountServerRuntime.TryOpenDotNetInstallPage())
                    MessageBox.Show(this,
                        "无法打开浏览器。请手动安装 .NET Runtime (x64)：\n" + AccountServerRuntime.DotNetDownloadUrl,
                        "安装提示", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return false;
            }
        }

        var missingFallback = AccountServerFallback.MissingFallbackBlockReason(App.Settings.RuntimeRoot, ep.PublicIp);
        if (missingFallback != null && problem.Contains("0.0.0.0 回退", StringComparison.Ordinal))
        {
            var choice = MessageBox.Show(
                this,
                AccountServerFallback.DeployPromptBody(App.Settings.RuntimeRoot, ep.PublicIp),
                AccountServerFallback.DeployPromptTitle,
                MessageBoxButtons.YesNo,
                MessageBoxIcon.Warning,
                MessageBoxDefaultButton.Button1);
            if (choice != DialogResult.Yes) return false;

            App.AppendRun("开始一键部署支持公网入口的账号服…");
            var (ok, message) = await Task.Run(() => AccountServerFallback.DeployToRuntime(App.Settings));
            App.AppendRun(message.Replace("\n", " | "));
            MessageBox.Show(this, message, ok ? "账号服已更新" : "部署失败",
                MessageBoxButtons.OK, ok ? MessageBoxIcon.Information : MessageBoxIcon.Error);
            if (!ok) return false;

            problem = App.Runner.CheckReady(LifecycleAction.Start);
            if (problem == null) return true;
        }

        MessageBox.Show(this, problem, "无法" + label, MessageBoxButtons.OK, MessageBoxIcon.Warning);
        return false;
    }

    async Task<bool> Execute(string label, LifecycleAction action)
    {
        if(emergencyRequested)return false;
        App.AppendRun("开始" + label + " " + (App.Snapshot?.AreaName ?? ""));
        var task = App.Runner.RunAsync(action);
        App.RequestRefresh();
        int code;
        try { code = await task; }
        catch (Exception ex)
        {
            App.AppendRun(label + "没有执行：" + ex.Message);
            App.RequestRefresh();
            return false;
        }
        if(emergencyRequested)return false;
        if (code != 0 && action == LifecycleAction.Start
            && !App.Runner.LastStartFailureIsNativeDllMissing
            && AccountServerProcessManager.NeedsForceStop(App.Settings))
        {
            var leftover = App.Runner.LastLines.Any(l =>
                l.Contains("leftover WsAccountServer", StringComparison.OrdinalIgnoreCase)
                || l.Contains("Account port(s)", StringComparison.OrdinalIgnoreCase)
                || l.Contains("auto stop-account", StringComparison.OrdinalIgnoreCase));
            if (leftover)
            {
                App.AppendRun("启动因账号端口残留失败，再自动强制清理一次并重试启动…");
                await SilentForceKillAccount();
                if(emergencyRequested)return false;
                code = await App.Runner.RunAsync(LifecycleAction.Start);
            }
            else
            {
                var choice = MessageBox.Show(this,
                    "启动失败，且检测到账号服仍可能占用 8011/8012/职业显示端口。\n\n是否立即强制结束本区 WsAccountServer 进程树？",
                    "清理残留账号服",
                    MessageBoxButtons.YesNo,
                    MessageBoxIcon.Warning,
                    MessageBoxDefaultButton.Button1);
                if (choice == DialogResult.Yes)
                    await ForceKillAccount(silentSuccess: true);
            }
        }
        App.RequestRefresh();
        return code == 0;
    }

    async Task SilentForceKillAccount()
    {
        if (App.Runner.Busy && !AccountServerProcessManager.NeedsForceStop(App.Settings))
            return;
        var (ok, message) = await Task.Run(() => AccountServerProcessManager.ForceStop(App.Settings, useScript: !App.Runner.Busy));
        App.AppendRun((ok ? "自动清理完成：" : "自动清理未完全成功：") + message.Replace("\n", " | "));
        App.RequestRefresh();
    }

    async Task ForceKillZone()
    {
        if(stoppingZone)return;
        if(MessageBox.Show(this,"强制关闭本区全部可确认归属的游戏服务、账号服及MySQL？\n\n会先终止卡住的启动流程，不等待Python锁。此方式不保证角色保存，仅在正常停止无效时使用。共享证书服和其他区不会关闭。","强制关闭本区",MessageBoxButtons.YesNo,MessageBoxIcon.Warning,MessageBoxDefaultButton.Button2)!=DialogResult.Yes)return;
        stoppingZone=true;emergencyRequested=true;killZone.Enabled=false;
        App.AppendRun("开始强制关闭本区：终止启动流程及本区服务，不等待生命周期锁…");App.RequestRefresh();
        try{
            var result=await Task.Run(()=>EmergencyZoneStop.Stop(App.Settings,App.Runner,App.AppendRun));
            var message="已结束 "+result.Stopped+" 个本区进程。"+(result.Ok?"本区已强制关闭。":"\n仍有未完成项：\n"+string.Join("\n",result.Problems));
            App.AppendRun(message.Replace("\n"," | "));MessageBox.Show(this,message,result.Ok?"强制关闭完成":"需要处理残留",MessageBoxButtons.OK,result.Ok?MessageBoxIcon.Information:MessageBoxIcon.Warning);
        }catch(Exception e){App.AppendRun("强制关闭未完成："+e.Message);MessageBox.Show(this,e.Message,"强制关闭未完成");}
        finally{stoppingZone=false;killZone.Enabled=true;App.RequestRefresh();}
    }

    async Task ForceKillAccount(bool silentSuccess = false)
    {
        if (stoppingAccount) return;
        var busy = App.Runner.Busy;
        if (busy && !AccountServerProcessManager.NeedsForceStop(App.Settings))
        {
            MessageBox.Show(this, "启停进行中，且未检测到账号端口占用。", "请稍候", MessageBoxButtons.OK, MessageBoxIcon.Information);
            return;
        }
        var intro = busy
            ? "启服/停服仍在进行（ws_runtime 可能占着生命周期锁）。\n只结束映像属于本区runtime/account的账号服，不等待Python生命周期锁；不会取消正在执行的启停。\n\n"
            : "";
        if (MessageBox.Show(this,
                intro + "强制结束本区 WsAccountServer（含子进程）？\n\n不会停游戏/MySQL；用于启动失败后清端口。\n\n目录：\n"
                + Path.Combine(App.Settings.RuntimeRoot, "account"),
                "强制结束账号服",
                MessageBoxButtons.YesNo,
                MessageBoxIcon.Warning,
                MessageBoxDefaultButton.Button2) != DialogResult.Yes)
            return;
        stoppingAccount = true;
        killAccount.Enabled = false;
        App.AppendRun("开始强制结束本区账号服（校验本区映像，不等待生命周期锁）…");
        try
        {
            var (ok, message) = await Task.Run(() => AccountServerProcessManager.ForceStop(App.Settings, useScript: !busy));
            App.AppendRun(message.Replace("\n", " | "));
            if (!silentSuccess)
                MessageBox.Show(this, message, ok ? "账号服已结束" : "未能完全释放",
                    MessageBoxButtons.OK, ok ? MessageBoxIcon.Information : MessageBoxIcon.Warning);
        }
        catch (Exception ex) { App.AppendRun("账号服结束失败：" + ex.Message); }
        finally { stoppingAccount = false; App.RequestRefresh(); }
    }

    static string FormatTfm(AccountServerRuntime.Probe probe)
    {
        var ver = probe.FrameworkVersion ?? "";
        if (ver.StartsWith("8.", StringComparison.Ordinal)) return "net8 / " + ver;
        if (ver.StartsWith("9.", StringComparison.Ordinal)) return "net9 / " + ver;
        if (ver.Length > 0) return ver;
        return probe.Kind == AccountServerRuntime.Kind.SelfContained ? "自包含" : "框架依赖";
    }
}

using CqyhConsole.Core;

namespace CqyhConsole.Ui.Pages;

public sealed class CertPage : PageBase
{
    readonly Label state;
    readonly Label exe;
    readonly DataGridView pointed;
    readonly TextBox tail;
    readonly Button openLog;
    string? logFile;
    string? logTitle;

    public CertPage(ConsoleApp app) : base(app)
    {
        Add(Theme.Hint("CertServer 监听固定端口 8111，全机只有一份，不随分区复制。各区 commonconfig.lua 里的 szCertServerAddr、dwCSPort 都指向它。" +
                       "Game 和 Manage 只在自己初始化时连一次，拿到数学表就断开，所以平时看不到长连接。"));

        var (card, body) = MakeCard(null);
        state = new Label { AutoSize = true, Font = Theme.H3, ForeColor = Theme.Ink, Margin = new Padding(0, 0, 0, 6) };
        exe = new Label { AutoSize = true, Font = Theme.Mono, ForeColor = Theme.Muted, Margin = new Padding(0, 0, 0, 8) };
        body.Controls.Add(state);
        body.Controls.Add(exe);
        body.Controls.Add(new Label
        {
            AutoSize = true, ForeColor = Theme.Muted, Font = Theme.Body, MaximumSize = new Size(1000, 0),
            Text = "这一期 CertServer 跟着区服一起启停：「开关」页启动时如果它没在运行会先拉起，正常停止时在 Game 退出后才关。" +
                   "现有脚本没有单独启停它的命令，区服运行时单独停它会让下次初始化失败，所以这里不提供单独的启停按钮。",
        });
        Add(card);

        pointed = Theme.Grid();
        pointed.Dock = DockStyle.Top;
        pointed.Height = 32 + 30 + 2;
        pointed.ScrollBars = ScrollBars.None;
        pointed.Columns.AddRange(
            Theme.Col("分区", 140),
            Theme.Col("指向它的配置", 420, mono: true),
            Theme.Col("地址", 140, mono: true),
            Theme.Col("说明", 200, fill: true));
        Add(pointed);

        var (logCard, logBody) = MakeCard("观察日志");
        tail = new TextBox
        {
            Multiline = true, ReadOnly = true, ScrollBars = ScrollBars.Vertical, WordWrap = false,
            BackColor = Theme.Side, ForeColor = Theme.SideText, Font = Theme.Mono, BorderStyle = BorderStyle.None,
            Size = new Size(1000, 200), Margin = new Padding(0, 0, 0, 8),
        };
        openLog = Theme.Ghost("打开完整日志");
        openLog.Click += (_, _) => { if (logFile != null) new LogViewerForm(logTitle ?? "CertServer", logFile).Show(FindForm()); };
        logBody.Controls.Add(tail);
        logBody.Controls.Add(ButtonRow(openLog));
        logBody.SizeChanged += (_, _) => tail.Width = Math.Max(300, Root.ClientSize.Width - 70);
        Add(logCard);
    }

    public override void Bind(RuntimeSnapshot s)
    {
        var cert = s["certserver"];
        var common = Path.Combine(App.Settings.GlobalConfig, "commonconfig.lua");
        var addr = PortConfig.ReadLuaString(common, "szCertServerAddr") ?? "?";
        var port = PortConfig.ReadLuaInt(common, "dwCSPort") ?? 0;
        s.Listeners.TryGetValue(port, out var listener);

        if (cert != null && cert.Alive)
            state.Text = "READY · PID " + cert.Pid + " · 监听 " + (cert.ListenPorts.Count > 0 ? string.Join(" ", cert.ListenPorts) : "未发现");
        else if (listener != 0)
            state.Text = "端口 " + port + " 被 PID " + listener + " 占着，但不是本工具记录的 CertServer";
        else
            state.Text = "已停止 · 端口 " + port + " 没有监听";
        state.ForeColor = cert?.Alive == true ? Theme.Ready : listener != 0 ? Theme.Bad : Theme.Muted;
        exe.Text = ServiceBinaries.ResolveExe(App.Settings, "certserver") ?? Path.Combine(App.Settings.Bin, "certserver", "certserver64_d.exe");

        pointed.Rows.Clear();
        pointed.Rows.Add(s.AreaName, common, addr + ":" + port,
            s.Phase == ZonePhase.Run ? "已取过表" : s.Phase == ZonePhase.Stop ? "区服未启动" : "区服未就绪");
        pointed.ClearSelection();

        logFile = cert?.LogFile;
        logTitle = "CertServer" + (cert?.Pid is int p ? " · PID " + p : "");
        openLog.Enabled = logFile != null && File.Exists(logFile);
        string text;
        if (logFile == null || !File.Exists(logFile)) text = "没有找到 CertServer 日志。";
        else
        {
            try
            {
                var lines = LogFiles.ReadTail(logFile, 32 * 1024).Split('\n').Select(l => l.TrimEnd('\r')).Where(l => l.Length > 0).TakeLast(60).ToList();
                text = lines.Count == 0 ? "日志文件是空的（服务端可能还在缓冲，或者用前台窗口在输出）。\r\n" + logFile : string.Join("\r\n", lines);
            }
            catch (IOException ex) { text = "读取失败：" + ex.Message; }
        }
        if (tail.Text != text)
        {
            tail.Text = text;
            tail.SelectionStart = tail.TextLength;
            tail.ScrollToCaret();
        }
    }
}

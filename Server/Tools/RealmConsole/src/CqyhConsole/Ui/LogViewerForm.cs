using System.Diagnostics;
using CqyhConsole.Core;

namespace CqyhConsole.Ui;

public sealed class LogViewerForm : Form
{
    const int TailBytes = 2 * 1024 * 1024;
    readonly string path;
    readonly RichTextBox body;
    readonly TextBox find;
    readonly CheckBox follow;
    readonly Label info;
    readonly System.Windows.Forms.Timer timer;
    long lastLength = -1;
    DateTime lastWrite;

    public LogViewerForm(string title, string path)
    {
        this.path = path;
        Text = "日志 · " + title;
        Size = new Size(1100, 760);
        StartPosition = FormStartPosition.CenterParent;
        BackColor = Theme.LogBack;
        Font = Theme.Body;

        var head = new Panel { Dock = DockStyle.Top, Height = 70, BackColor = Theme.Side, Padding = new Padding(16, 8, 16, 8) };
        head.Controls.Add(new Label { Text = title, Font = Theme.BannerName, ForeColor = Color.White, AutoSize = true, Location = new Point(13, 4) });
        info = new Label { Font = Theme.Small, ForeColor = Theme.SideMuted, AutoSize = true, Location = new Point(16, 46) };
        head.Controls.Add(info);

        var bar = new FlowLayoutPanel { Dock = DockStyle.Top, Height = 40, BackColor = Color.FromArgb(0x2a, 0x24, 0x1f), Padding = new Padding(10, 6, 10, 4), WrapContents = false };
        find = new TextBox { Width = 360, BackColor = Theme.LogBack, ForeColor = Theme.LogText, BorderStyle = BorderStyle.FixedSingle, PlaceholderText = "查找，回车找下一个" };
        var next = Theme.Button("找下一个", Theme.Paper, Theme.Ink);
        var reload = Theme.Button("刷新", Theme.Paper, Theme.Ink);
        var folder = Theme.Button("打开所在文件夹", Theme.Paper, Theme.Ink);
        follow = new CheckBox { Text = "跟随末尾", Checked = true, ForeColor = Theme.LogText, AutoSize = true, Margin = new Padding(8, 5, 0, 0) };
        bar.Controls.AddRange(new Control[] { find, next, reload, folder, follow });

        body = new RichTextBox
        {
            Dock = DockStyle.Fill, ReadOnly = true, BorderStyle = BorderStyle.None, WordWrap = false,
            BackColor = Theme.LogBack, ForeColor = Theme.LogText, Font = Theme.Mono, DetectUrls = false, HideSelection = false,
        };
        var pad = new Panel { Dock = DockStyle.Fill, Padding = new Padding(12, 8, 4, 4), BackColor = Theme.LogBack };
        pad.Controls.Add(body);
        Controls.Add(pad);
        Controls.Add(bar);
        Controls.Add(head);

        next.Click += (_, _) => FindNext();
        find.KeyDown += (_, e) => { if (e.KeyCode == Keys.Enter) { e.SuppressKeyPress = true; FindNext(); } };
        reload.Click += (_, _) => Reload(force: true);
        folder.Click += (_, _) => Process.Start(new ProcessStartInfo("explorer.exe", "/select,\"" + path + "\"") { UseShellExecute = true });

        timer = new System.Windows.Forms.Timer { Interval = 2000 };
        timer.Tick += (_, _) => { if (follow.Checked) Reload(force: false); };
        Shown += (_, _) => { Reload(force: true); timer.Start(); };
        FormClosed += (_, _) => timer.Dispose();
    }

    void Reload(bool force)
    {
        try
        {
            var fi = new FileInfo(path);
            if (!fi.Exists) { info.Text = "文件不存在：" + path; return; }
            if (!force && fi.Length == lastLength && fi.LastWriteTimeUtc == lastWrite) return;
            lastLength = fi.Length;
            lastWrite = fi.LastWriteTimeUtc;
            var text = LogFiles.ReadTail(path, TailBytes);
            body.Text = text.Length == 0 ? "（日志为空。前台窗口模式下服务端可能只往自己的控制台窗口写，文件要等缓冲刷出。）" : text;
            info.Text = path + " · " + FormatSize(fi.Length) + (fi.Length > TailBytes ? " · 只显示最后 2MB" : "") + " · 更新于 " + fi.LastWriteTime.ToString("HH:mm:ss");
            if (follow.Checked) { body.SelectionStart = body.TextLength; body.ScrollToCaret(); }
        }
        catch (IOException ex) { info.Text = "读取失败：" + ex.Message; }
        catch (UnauthorizedAccessException) { info.Text = "没有权限读取：" + path; }
    }

    void FindNext()
    {
        var q = find.Text;
        if (q.Length == 0) return;
        follow.Checked = false;
        int from = body.SelectionStart + body.SelectionLength;
        int at = body.Find(q, Math.Min(from, body.TextLength), RichTextBoxFinds.None);
        if (at < 0) at = body.Find(q, 0, RichTextBoxFinds.None);
        if (at < 0) { info.Text = "没找到：" + q; return; }
        body.ScrollToCaret();
    }

    static string FormatSize(long n) => n >= 1 << 20 ? (n / 1048576.0).ToString("0.0") + " MB" : (n / 1024.0).ToString("0.0") + " KB";
}

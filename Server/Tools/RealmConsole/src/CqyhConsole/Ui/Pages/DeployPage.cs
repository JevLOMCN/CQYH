using System.Diagnostics;
using CqyhConsole.Core;

namespace CqyhConsole.Ui.Pages;

public sealed class DeployPage : PageBase
{
    readonly TextBox releaseRootBox;
    readonly TextBox runtimeBox;
    readonly Label summary;
    readonly DataGridView grid;
    readonly Label warn;

    public DeployPage(ConsoleApp app) : base(app)
    {
        Add(Theme.Hint("这一页对照 release 包布局做校验，并把控制台的运行根指向候选 runtime。" +
                       "不会改写受保护的现网目录（默认 D:\\1.05\\server-runtime-ws）。开区/停服仍走「开关」页的 ws_runtime.py。" +
                       "Guard（GD）监听 127.0.0.1:8810；Manage 连不上会刷 GD disconnected / ShareMem net connect failed。" +
                       "校验项含 dwGuardPort、credentials.json、bin\\log 可写；运行中可在「运行窗口」看 Guard 或执行 python control.py guard-status。"));

        warn = Add(Theme.Warn(""));
        var (card, body) = MakeCard("路径");
        body.Controls.Add(new Label { Text = "release 根目录（含 runtime / account / 清单）", AutoSize = true, ForeColor = Theme.Muted });
        releaseRootBox = new TextBox { Width = 760, Font = Theme.Mono, Text = app.Settings.ReleaseRoot };
        body.Controls.Add(releaseRootBox);
        body.Controls.Add(new Label { Text = "当前控制台管理的 runtime", AutoSize = true, ForeColor = Theme.Muted, Margin = new Padding(0, 8, 0, 0) });
        runtimeBox = new TextBox { Width = 760, Font = Theme.Mono, ReadOnly = true, Text = app.Settings.RuntimeRoot };
        body.Controls.Add(runtimeBox);

        var browseRelease = Theme.Ghost("浏览 release…");
        var validate = Theme.Ok("校验 release 布局");
        var pointRelease = Theme.Ghost("指向 release\\runtime");
        var pointLive = Theme.Ghost("指回现网 runtime");
        var openNotes = Theme.Ghost("打开发布说明");
        var openFolder = Theme.Ghost("打开 release 目录");
        browseRelease.Click += (_, _) => BrowseRelease();
        validate.Click += (_, _) => RunValidate();
        pointRelease.Click += (_, _) => PointTo(Path.Combine(releaseRootBox.Text.Trim(), "runtime"), "release 候选");
        pointLive.Click += (_, _) =>
        {
            var live = App.Settings.ProtectedRuntimeRoots.FirstOrDefault() ?? @"D:\1.05\server-runtime-ws";
            PointTo(live, "现网");
        };
        openNotes.Click += (_, _) => OpenPath(Path.Combine(releaseRootBox.Text.Trim(), "RELEASE_NOTES.zh-CN.md"));
        openFolder.Click += (_, _) => OpenPath(releaseRootBox.Text.Trim());
        body.Controls.Add(ButtonRow(browseRelease, validate, pointRelease, pointLive, openNotes, openFolder));
        Add(card);

        summary = Add(new Label { AutoSize = true, Font = Theme.Bold, ForeColor = Theme.Ink, Margin = new Padding(0, 4, 0, 8) });
        grid = Theme.Grid();
        grid.Columns.AddRange(
            Theme.Col("结果", 70),
            Theme.Col("说明", 280),
            Theme.Col("路径", 520, fill: true, mono: true));
        Add(grid, fill: true);
        RunValidate();
    }

    public override void Bind(RuntimeSnapshot s)
    {
        runtimeBox.Text = App.Settings.RuntimeRoot;
        var protectedLive = App.Settings.IsProtectedRuntime();
        warn.Text = protectedLive
            ? "当前指向受保护现网目录，只允许状态观察和启停；部署覆盖被禁止。"
            : "当前指向候选/独立 runtime。启停只影响这个目录。共用端口或数据库前，必须先停现网。";
        warn.Visible = true;
    }

    void BrowseRelease()
    {
        using var dlg = new FolderBrowserDialog
        {
            Description = "选择 release 根目录（例如 ws-release-20261201-v2）",
            UseDescriptionForTitle = true,
            SelectedPath = Directory.Exists(releaseRootBox.Text) ? releaseRootBox.Text : @"D:\1.05\releases",
        };
        if (dlg.ShowDialog(this) != DialogResult.OK) return;
        releaseRootBox.Text = dlg.SelectedPath;
        App.Settings.ReleaseRoot = dlg.SelectedPath;
        App.Settings.Save();
        RunValidate();
    }

    void RunValidate()
    {
        var root = releaseRootBox.Text.Trim();
        App.Settings.ReleaseRoot = root;
        try { App.Settings.Save(); } catch { /* ignore save race */ }
        var result = ReleaseLayout.ValidateReleaseRoot(root);
        var hint = ReleaseLayout.ReadManifestHint(root);
        summary.Text = (result.Ok ? "布局校验通过" : "布局校验未通过") +
                       " · " + (result.VersionHint ?? Path.GetFileName(root)) +
                       (hint != null ? " · " + hint : "") +
                       " · 当前 runtime " + App.Settings.RuntimeRoot +
                       (ServiceBinaries.IsReleaseNamed(App.Settings) ? " · 程序名=Release" : " · 程序名=Debug/_d 或混合");
        summary.ForeColor = result.Ok ? Theme.Ready : Theme.Bad;
        grid.Rows.Clear();
        foreach (var item in result.Items)
            grid.Rows.Add(item.Ok ? "OK" : (item.Required ? "缺" : "可选"), item.Detail, item.Path);
        grid.ClearSelection();
    }

    void PointTo(string runtime, string label)
    {
        try
        {
            if (App.Runner.Busy)
            {
                MessageBox.Show(this, "启停进行中，不能切换运行目录。", "无法切换", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }
            var full = ConsoleSettings.Normalize(runtime);
            if (MessageBox.Show(this,
                    "把控制台管理目标切换到" + label + "？\n\n" + full +
                    "\n\n之后「开关 / 运行窗口 / 端口」都针对这个目录。不会自动启停进程。",
                    "切换 runtime", MessageBoxButtons.YesNo, MessageBoxIcon.Question, MessageBoxDefaultButton.Button2) != DialogResult.Yes)
                return;
            App.RetargetRuntime(full);
            runtimeBox.Text = App.Settings.RuntimeRoot;
            App.AppendRun("控制台改指向 " + App.Settings.RuntimeRoot + "（protectedRuntimeRoots 已同步）");
            RunValidate();
            App.RequestRefresh();
        }
        catch (Exception ex)
        {
            MessageBox.Show(this, ex.Message, "切换失败", MessageBoxButtons.OK, MessageBoxIcon.Error);
        }
    }

    static void OpenPath(string path)
    {
        if (string.IsNullOrWhiteSpace(path) || (!File.Exists(path) && !Directory.Exists(path)))
        {
            MessageBox.Show("路径不存在：" + path, "打开", MessageBoxButtons.OK, MessageBoxIcon.Information);
            return;
        }
        Process.Start(new ProcessStartInfo { FileName = path, UseShellExecute = true });
    }
}

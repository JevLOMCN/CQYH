using CqyhConsole.Core;

namespace CqyhConsole.Ui.Pages;

public sealed class BoardPage : PageBase
{
    readonly DataGridView grid;
    readonly Label summary;
    List<ServiceStatus> rows = new();

    public BoardPage(ConsoleApp app) : base(app)
    {
        Add(Theme.Hint("本区要开的窗口是下面这些。CertServer 全机只有一份，到「CertServer」页观察。" +
                       "状态按 processes.json 里记录的 PID 核对镜像路径和创建时间，不会因为 PID 被别的进程复用而误判。" +
                       "端口通不代表 READY，Game 要等日志出现 all servers are ready。双击一行看这个服务的日志。"));
        summary = Add(new Label { AutoSize = true, Font = Theme.Bold, ForeColor = Theme.Ink, Margin = new Padding(0, 0, 0, 8) });

        grid = Theme.Grid();
        grid.Columns.AddRange(
            Theme.Col("窗口", 150),
            Theme.Col("进程", 130),
            Theme.Col("状态", 96),
            Theme.Col("PID", 70, mono: true),
            Theme.Col("监听", 170, mono: true),
            Theme.Col("最近一行", 300, fill: true, mono: true));
        grid.CellPainting += PaintState;
        grid.CellDoubleClick += (_, e) => { if (e.RowIndex >= 0 && e.RowIndex < rows.Count) OpenLog(rows[e.RowIndex]); };
        grid.CellToolTipTextNeeded += (_, e) =>
        {
            if (e.RowIndex >= 0 && e.RowIndex < rows.Count)
                e.ToolTipText = rows[e.RowIndex].Def.Duty + (rows[e.RowIndex].LogFile is { } f ? "\n日志：" + f : "\n没有找到日志文件");
        };
        Add(grid, fill: true);
    }

    public override void Bind(RuntimeSnapshot s)
    {
        rows = s.Services.ToList();
        int keepRow = grid.CurrentCell?.RowIndex ?? -1;
        int firstRow = grid.FirstDisplayedScrollingRowIndex;
        grid.Rows.Clear();
        foreach (var r in rows)
        {
            var window = r.Def.Window + (r.Def.Shared ? "（共用）" : "");
            var exe = r.Def.Key switch
            {
                "mysql" => "mysqld",
                "account" => ServiceBinaries.Label(App.Settings, "account"),
                _ => ServiceBinaries.Label(App.Settings, r.Def.Key),
            };
            var listen = r.ListenPorts.Count > 0 ? string.Join("  ", r.ListenPorts) : r.Alive ? (r.Def.Key == "gameserver" ? "不对外监听，经 Gate" : "无 IPv4 监听") : "—";
            var line = r.Alive || r.Recorded ? r.LastLine : "窗口未打开";
            grid.Rows.Add(window, exe, "", r.Alive ? r.Pid?.ToString() : r.Recorded ? r.Pid + "（已退出）" : "—", listen, line);
        }
        if (keepRow >= 0 && keepRow < grid.Rows.Count) grid.CurrentCell = grid.Rows[keepRow].Cells[0];
        else grid.ClearSelection();
        if (firstRow >= 0 && firstRow < grid.Rows.Count) grid.FirstDisplayedScrollingRowIndex = firstRow;

        var core = s.Services.Where(x => x.Def.Core).ToList();
        summary.Text = s.AreaName + " · " + Theme.PhaseText(s.Phase) + " · 核心服务 " + core.Count(x => x.Alive) + "/" + core.Count +
                       " 在运行 · Game " + (s.GameReady ? "已报告 READY" : "未报告 READY");
        summary.ForeColor = s.Phase == ZonePhase.Bad ? Theme.Bad : Theme.Ink;
    }

    void PaintState(object? sender, DataGridViewCellPaintingEventArgs e)
    {
        if (e.ColumnIndex != 2 || e.RowIndex < 0 || e.RowIndex >= rows.Count || e.Graphics == null) return;
        e.PaintBackground(e.CellBounds, (e.State & DataGridViewElementStates.Selected) != 0);
        var (text, color) = Theme.Tag(rows[e.RowIndex].State);
        Theme.DrawPill(e.Graphics, e.CellBounds, text, color, Theme.Small);
        e.Handled = true;
    }

    void OpenLog(ServiceStatus s)
    {
        if (s.LogFile == null || !File.Exists(s.LogFile))
        {
            MessageBox.Show(this, s.Def.Window + " 没有找到日志文件。" + (s.Pid == null ? "这个服务还没启动过。" : "按 PID " + s.Pid + " 在日志目录里没找到。"),
                "日志", MessageBoxButtons.OK, MessageBoxIcon.Information);
            return;
        }
        new LogViewerForm(s.Def.Window + (s.Pid is int p ? " · PID " + p : ""), s.LogFile).Show(FindForm());
    }
}

using System.Diagnostics;
using CqyhConsole.Core;

namespace CqyhConsole.Ui.Pages;

public sealed class PortsPage : PageBase
{
    readonly DataGridView grid;
    readonly Label warn;
    readonly Label entry;
    readonly Dictionary<int, string> processNames = new();
    readonly List<(SvcState State, string Text)> marks = new();

    public PortsPage(ConsoleApp app) : base(app)
    {
        Add(Theme.Hint("端口来自 bin\\globalconfig 下的 lua 和 runtime-layout.json。" +
                       "「访问」一列读系统 TCP 监听表，不连接服务端。对外 IP/WS/账号端口请用顶部「目录与入口」修改（写入 runtime-layout.json）。"));
        warn = Add(Theme.Warn(""));
        var (card, body) = MakeCard("玩家入口");
        entry = new Label { AutoSize = true, Font = Theme.Mono, ForeColor = Theme.Ink, Margin = new Padding(0, 0, 0, 6) };
        body.Controls.Add(entry);
        var recheck = Theme.Ghost("重新检查");
        recheck.Click += (_, _) => App.RequestRefresh();
        var edit = Theme.Ok("修改入口 IP/端口");
        edit.Click += (_, _) =>
        {
            if (FindForm() is MainForm main) main.OpenSetup();
        };
        body.Controls.Add(ButtonRow(edit, recheck));
        Add(card);

        grid = Theme.Grid();
        grid.Columns.AddRange(
            Theme.Col("用途", 200),
            Theme.Col("端口", 70, mono: true),
            Theme.Col("访问", 120),
            Theme.Col("监听进程", 220, mono: true),
            Theme.Col("配置来源", 300, fill: true, mono: true));
        grid.CellPainting += (_, e) =>
        {
            if (e.ColumnIndex != 2 || e.RowIndex < 0 || e.RowIndex >= marks.Count || e.Graphics == null) return;
            e.PaintBackground(e.CellBounds, (e.State & DataGridViewElementStates.Selected) != 0);
            var (state, text) = marks[e.RowIndex];
            var color = state switch { SvcState.Ready => Theme.Ready, SvcState.Bad => Theme.Bad, SvcState.Wait => Theme.Wait, _ => Theme.Down };
            Theme.DrawPill(e.Graphics, e.CellBounds, text, color, Theme.Small);
            e.Handled = true;
        };
        Add(grid, fill: true);
    }

    public override void Bind(RuntimeSnapshot s)
    {
        var layout = s.Layout;
        entry.Text = layout != null
            ? "WS 客户端入口 " + layout.WsEndpoint + "    原生入口 " + layout.NativeEndpoint + "    账号服 " + layout.AccountMainPort
            : "没有 runtime-layout.json，读不到 WS 入口";

        var duplicates = s.Ports.GroupBy(p => p.Port).Where(g => g.Select(x => x.Owner).Distinct().Count() > 1).ToList();
        warn.Text = duplicates.Count == 0
            ? "配置里没有两个不同服务写同一个端口。"
            : string.Join("\n", duplicates.Select(g => g.Any(x => x.StartPort)
                ? "端口 " + g.Key + " 同时写给了：" + string.Join("、", g.Select(x => x.Label)) + "。Gate 的是起始端口，被占用时会自动往上顺延，所以不冲突，但实际端口要看下表。"
                : "端口 " + g.Key + " 同时写给了：" + string.Join("、", g.Select(x => x.Label)) + "。同一台机器上只有一个能真正监听它。"));

        int first = grid.FirstDisplayedScrollingRowIndex;
        grid.Rows.Clear();
        marks.Clear();
        processNames.Clear();
        foreach (var p in s.Ports)
        {
            s.Listeners.TryGetValue(p.Port, out var pid);
            var owner = s[p.Owner];
            (SvcState, string) mark;
            string who = pid == 0 ? "—" : pid + "  " + NameOf(pid);
            int? shifted = p.StartPort && owner is { Alive: true } && (pid == 0 || !s.OwnedBy(owner, pid))
                ? owner.ListenPorts.Where(x => x > p.Port && x < p.Port + 32).Select(x => (int?)x).FirstOrDefault()
                : null;
            if (shifted is int real)
            {
                mark = (SvcState.Ready, "顺延到 " + real);
                who = s.Listeners[real] + "  " + NameOf(s.Listeners[real]) + "（" + p.Port + (pid == 0 ? " 空闲" : " 被 " + NameOf(pid) + " 占") + "）";
            }
            else if (pid == 0) mark = (SvcState.Down, "未监听");
            else if (owner == null || s.OwnedBy(owner, pid)) mark = (SvcState.Ready, "监听中");
            else mark = (SvcState.Bad, "被其他进程占用");
            marks.Add(mark);
            grid.Rows.Add(p.Label, p.Port, "", who, p.Source + " · " + p.Field);
        }
        if (first >= 0 && first < grid.Rows.Count) grid.FirstDisplayedScrollingRowIndex = first;
        grid.ClearSelection();
    }

    string NameOf(int pid)
    {
        if (processNames.TryGetValue(pid, out var name)) return name;
        try { name = Process.GetProcessById(pid).ProcessName; }
        catch (ArgumentException) { name = "已退出"; }
        catch (InvalidOperationException) { name = "已退出"; }
        processNames[pid] = name;
        return name;
    }
}

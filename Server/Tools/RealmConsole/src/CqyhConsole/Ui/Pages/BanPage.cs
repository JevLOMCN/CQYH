using CqyhConsole.Core;

namespace CqyhConsole.Ui.Pages;

public sealed class BanPage : PageBase
{
    readonly Label status;
    readonly DataGridView grid;

    public BanPage(ConsoleApp app) : base(app)
    {
        Add(Theme.Hint("只读列出当前角色库里能识别到的封禁记录。解封/永久删除会改库，第一阶段不做写操作；GM 相关能力按要求跳过。"));
        status = Add(new Label { AutoSize = true, ForeColor = Theme.Muted, Margin = new Padding(0, 0, 0, 8), MaximumSize = new Size(1000, 0) });
        var refresh = Theme.Ok("刷新封禁列表");
        refresh.Click += (_, _) => LoadBans();
        Add(ButtonRow(refresh));
        grid = Theme.Grid();
        grid.Columns.AddRange(
            Theme.Col("列1", 140, mono: true),
            Theme.Col("列2", 140, mono: true),
            Theme.Col("列3", 120, mono: true),
            Theme.Col("列4", 120, mono: true),
            Theme.Col("其余", 360, fill: true, mono: true));
        Add(grid, fill: true);
    }

    public override void Bind(RuntimeSnapshot s)
    {
        var db = DbConfig.LoadGameDb(App.Settings);
        status.Text = "库 " + db.RoleDb + " @ " + db.Host + ":" + db.Port;
    }

    void LoadBans()
    {
        grid.Rows.Clear();
        var attempts = new[]
        {
            "SELECT * FROM ban_list LIMIT 100",
            "SELECT * FROM account_ban LIMIT 100",
            "SELECT * FROM forbid LIMIT 100",
            "SHOW TABLES LIKE '%ban%'",
        };
        foreach (var sql in attempts)
        {
            var (ok, msg, rows) = DbConfig.Query(App.Settings, sql);
            status.Text = msg + (ok ? "" : " · " + sql);
            status.ForeColor = ok ? Theme.Ready : Theme.Bad;
            if (!ok) continue;
            foreach (var r in rows)
            {
                var cells = new object[5];
                for (int i = 0; i < 4; i++) cells[i] = i < r.Length ? r[i] : "";
                cells[4] = r.Length > 4 ? string.Join(" | ", r.Skip(4)) : "";
                grid.Rows.Add(cells);
            }
            grid.ClearSelection();
            if (rows.Count == 0 && sql.StartsWith("SHOW", StringComparison.OrdinalIgnoreCase))
                status.Text = "没有匹配的封禁表，或表为空。";
            return;
        }
        MessageBox.Show(this, "无法读取封禁表。请先在「数据库」页确认连通，再视库表结构调整。", "封禁", MessageBoxButtons.OK, MessageBoxIcon.Information);
    }
}

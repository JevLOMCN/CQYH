using CqyhConsole.Core;

namespace CqyhConsole.Ui.Pages;

public sealed class RolesPage : PageBase
{
    readonly TextBox query;
    readonly Label status;
    readonly DataGridView grid;

    public RolesPage(ConsoleApp app) : base(app)
    {
        Add(Theme.Hint("按当前 runtime 的角色库只读查询。表结构因版本可能不同，会依次尝试常见列名。" +
                       "不跨区。删除物品/改档属于后续能力，本页不做写操作。"));
        status = Add(new Label { AutoSize = true, ForeColor = Theme.Muted, Margin = new Padding(0, 0, 0, 8), MaximumSize = new Size(1000, 0) });
        var row = new FlowLayoutPanel { AutoSize = true, WrapContents = true, Margin = new Padding(0, 0, 0, 8) };
        query = new TextBox { Width = 220, PlaceholderText = "账号或角色名" };
        var search = Theme.Ok("查询本区");
        search.Click += (_, _) => Search();
        row.Controls.Add(query);
        row.Controls.Add(search);
        Add(row);
        grid = Theme.Grid();
        grid.Columns.AddRange(
            Theme.Col("列1", 140, mono: true),
            Theme.Col("列2", 140, mono: true),
            Theme.Col("列3", 100, mono: true),
            Theme.Col("列4", 80, mono: true),
            Theme.Col("列5", 120, mono: true),
            Theme.Col("其余", 260, fill: true, mono: true));
        Add(grid, fill: true);
    }

    public override void Bind(RuntimeSnapshot s)
    {
        var db = DbConfig.LoadGameDb(App.Settings);
        status.Text = "库 " + db.RoleDb + " @ " + db.Host + ":" + db.Port + " · " + App.Settings.RuntimeRoot;
    }

    void Search()
    {
        grid.Rows.Clear();
        var q = query.Text.Trim().Replace("'", "''");
        if (q.Length == 0)
        {
            MessageBox.Show(this, "输入账号或角色名。", "查询", MessageBoxButtons.OK, MessageBoxIcon.Information);
            return;
        }
        var attempts = new[]
        {
            $"SELECT AccountName, RoleName, Level, MapID, RoleID FROM role_base WHERE RoleName LIKE '%{q}%' OR AccountName LIKE '%{q}%' LIMIT 50",
            $"SELECT szAccount, szRoleName, nLevel, nMapID, dwRoleID FROM role WHERE szRoleName LIKE '%{q}%' OR szAccount LIKE '%{q}%' LIMIT 50",
            $"SHOW TABLES",
        };
        foreach (var sql in attempts)
        {
            var (ok, msg, rows) = DbConfig.Query(App.Settings, sql);
            status.Text = msg + (ok ? "" : " · SQL: " + sql);
            status.ForeColor = ok ? Theme.Ready : Theme.Bad;
            if (!ok) continue;
            foreach (var r in rows)
            {
                var cells = new object[6];
                for (int i = 0; i < 5; i++) cells[i] = i < r.Length ? r[i] : "";
                cells[5] = r.Length > 5 ? string.Join(" | ", r.Skip(5)) : "";
                grid.Rows.Add(cells);
            }
            if (rows.Count > 0 || !sql.StartsWith("SHOW", StringComparison.OrdinalIgnoreCase))
            {
                grid.ClearSelection();
                return;
            }
        }
        MessageBox.Show(this, "查询失败或表结构不匹配。可先看状态行的错误，或到「数据库」页测试连接。", "角色查询", MessageBoxButtons.OK, MessageBoxIcon.Warning);
    }
}

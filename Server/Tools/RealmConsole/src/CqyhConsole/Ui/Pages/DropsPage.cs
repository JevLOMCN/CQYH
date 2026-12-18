using CqyhConsole.Core;

namespace CqyhConsole.Ui.Pages;

public sealed class DropsPage : PageBase
{
    readonly TextBox query;
    readonly Label pathLabel;
    readonly DataGridView grid;

    public DropsPage(ConsoleApp app) : base(app)
    {
        Add(Theme.Hint("内置爆率编辑器直接绑定当前分区的drop_npc_id.txt与drop_group.txt，支持怪物掉落、物品与概率编辑并自动备份。保存后正常重启生效。"));
        pathLabel = Add(new Label { AutoSize = true, Font = Theme.Mono, ForeColor = Theme.Muted, Margin = new Padding(0, 0, 0, 8) });
        var row = new FlowLayoutPanel { AutoSize = true, WrapContents = true, Margin = new Padding(0, 0, 0, 8) };
        query = new TextBox { Width = 220, PlaceholderText = "怪物 ID 或名字" };
        var search = Theme.Ok("定位");
        var openFiles = Theme.Ghost("打开 setting 目录");
        var openEditor = Theme.Ok("内置爆率编辑器");
        search.Click += (_, _) => Search();
        openFiles.Click += (_, _) =>
        {
            try { GameFiles.OpenExplorer(App.Settings.SettingDir); }
            catch (Exception ex) { MessageBox.Show(this, ex.Message, "打开", MessageBoxButtons.OK, MessageBoxIcon.Warning); }
        };
        openEditor.Click += (_, _) =>
        {
            try
            {
                var form = new MonsterDrops.EditorForm(App.Settings.Bin);
                form.Show(this);
            }
            catch (Exception ex) { MessageBox.Show(this, ex.Message, "爆率编辑器", MessageBoxButtons.OK, MessageBoxIcon.Information); }
        };
        row.Controls.Add(query);
        row.Controls.Add(search);
        row.Controls.Add(openFiles);
        row.Controls.Add(openEditor);
        Add(row);
        grid = Theme.Grid();
        grid.Columns.AddRange(
            Theme.Col("模板", 80, mono: true),
            Theme.Col("名字", 160),
            Theme.Col("行预览", 600, fill: true, mono: true));
        Add(grid, fill: true);
    }

    public override void Bind(RuntimeSnapshot s)
    {
        pathLabel.Text = GameFiles.DropNpcPath(App.Settings) +
                         (File.Exists(GameFiles.DropNpcPath(App.Settings)) ? "" : "（文件不存在）");
    }

    void Search()
    {
        grid.Rows.Clear();
        foreach (var hit in GameFiles.SearchDrops(App.Settings, query.Text))
            grid.Rows.Add(hit.TemplateId, hit.Name, hit.Preview);
        if (grid.Rows.Count == 0)
            MessageBox.Show(this, "没有匹配行。确认 runtime 指向正确，且关键字是模板 ID 或怪物名。", "爆率", MessageBoxButtons.OK, MessageBoxIcon.Information);
        grid.ClearSelection();
    }
}

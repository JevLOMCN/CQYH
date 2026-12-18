#nullable disable
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Windows.Forms;

namespace MonsterDrops
{
    public partial class EditorForm
    {
        readonly SourceSyncEngine syncEngine = new SourceSyncEngine();
        TextBox syncDropBox, syncDataBox, syncServerBox, syncFindBox;
        NumericUpDown syncRate;
        DataGridView syncMonsterGrid, syncLineGrid;
        Label syncState;
        SourceMonsterView syncCurrent;
        bool syncBinding;

        void BuildSourceSyncTab()
        {
            var page = new TabPage("源服同步");
            var root = new TableLayoutPanel { Dock = DockStyle.Fill, ColumnCount = 1, RowCount = 3 };
            root.RowStyles.Add(new RowStyle(SizeType.AutoSize));
            root.RowStyles.Add(new RowStyle(SizeType.AutoSize));
            root.RowStyles.Add(new RowStyle(SizeType.Percent, 100));
            var paths = new TableLayoutPanel { AutoSize = true, ColumnCount = 3, Dock = DockStyle.Top, Padding = new Padding(6, 4, 6, 0) };
            paths.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));
            paths.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100));
            paths.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));
            syncDropBox = new TextBox { Anchor = AnchorStyles.Left | AnchorStyles.Right };
            syncDataBox = new TextBox { Anchor = AnchorStyles.Left | AnchorStyles.Right };
            syncServerBox = new TextBox { Anchor = AnchorStyles.Left | AnchorStyles.Right };
            AddPath(paths, 0, "源服爆率文件夹", syncDropBox, () => Browse(syncDropBox, "选择怪物爆率文件夹"));
            AddPath(paths, 1, "源服数据根", syncDataBox, () => Browse(syncDataBox, "选择含 Npc数据 和 物品数据 的 System 目录"));
            AddPath(paths, 2, "目标服务端", syncServerBox, () => Browse(syncServerBox, "选择含 commonconfig 的服务端根目录"));
            var bar = new FlowLayoutPanel { AutoSize = true, Dock = DockStyle.Top, Padding = new Padding(6, 0, 6, 4) };
            bar.Controls.Add(new Label { Text = "几率降低倍数", AutoSize = true, Margin = new Padding(3, 8, 3, 3) });
            syncRate = new NumericUpDown { Minimum = 1, Maximum = 100, Value = 3, Width = 60, Margin = new Padding(3, 4, 8, 3) };
            bar.Controls.Add(syncRate);
            Btn(bar, "读取爆率", SyncLoad);
            Btn(bar, "同步全部", SyncAll);
            Btn(bar, "同步当前怪物", SyncCurrent);
            bar.Controls.Add(new Label { Text = "ID或名字", AutoSize = true, Margin = new Padding(12, 8, 3, 3) });
            syncFindBox = new TextBox { Width = 140, Margin = new Padding(3, 4, 3, 3) };
            bar.Controls.Add(syncFindBox);
            Btn(bar, "定位", SyncLocate);
            Btn(bar, "按ID或名字同步", SyncFind);
            var split = new SplitContainer { Dock = DockStyle.Fill, Orientation = Orientation.Vertical };
            syncMonsterGrid = Grid();
            syncLineGrid = Grid();
            Columns(syncMonsterGrid, new[] { "TargetId", "Name", "WsName", "Status", "Lines", "CallText" }, new[] { "模板ID", "源服名字", "当前服名字", "状态", "行数", "并入" }, new[] { true, true, true, true, true, true });
            Columns(syncLineGrid, new[] { "Group", "Denom", "Item", "Min", "Max", "Note" }, new[] { "分组", "1/N 的 N", "物品名", "最少", "最多", "同步预览" }, new[] { false, false, false, false, false, true });
            syncLineGrid.DataError += OnDataError;
            var left = new TableLayoutPanel { Dock = DockStyle.Fill, RowCount = 2, ColumnCount = 1 };
            left.RowStyles.Add(new RowStyle(SizeType.AutoSize));
            left.RowStyles.Add(new RowStyle(SizeType.Percent, 100));
            var filter = new TextBox { Margin = new Padding(4) };
            var filterRow = new FlowLayoutPanel { AutoSize = true, Padding = new Padding(4, 2, 4, 2) };
            filterRow.Controls.Add(new Label { Text = "筛选", AutoSize = true, Margin = new Padding(3, 6, 3, 3) });
            filter.Width = 220;
            filterRow.Controls.Add(filter);
            left.Controls.Add(filterRow, 0, 0);
            left.Controls.Add(syncMonsterGrid, 0, 1);
            var right = new TableLayoutPanel { Dock = DockStyle.Fill, RowCount = 3, ColumnCount = 1 };
            right.RowStyles.Add(new RowStyle(SizeType.AutoSize));
            right.RowStyles.Add(new RowStyle(SizeType.Percent, 100));
            right.RowStyles.Add(new RowStyle(SizeType.AutoSize));
            var lineBar = new FlowLayoutPanel { AutoSize = true, Padding = new Padding(4, 2, 4, 2) };
            Btn(lineBar, "保存当前TXT", SyncSaveTxt);
            Btn(lineBar, "新增一行", SyncAddLine);
            Btn(lineBar, "删除一行", SyncDeleteLine);
            syncState = new Label { AutoSize = true, Dock = DockStyle.Fill, MaximumSize = new Size(700, 0), Padding = new Padding(6, 2, 6, 4), ForeColor = Color.DarkSlateGray, Text = "指定爆率文件夹和目标服务端后点“读取爆率”。表格里改的是源服 TXT：分组号相同且相邻的行是互斥组，0 表示单独判断。同步使用表格里的当前内容。" };
            right.SizeChanged += (s, e) => { syncState.MaximumSize = new Size(Math.Max(280, right.ClientSize.Width - 16), 0); };
            right.Controls.Add(lineBar, 0, 0);
            right.Controls.Add(syncLineGrid, 0, 1);
            right.Controls.Add(syncState, 0, 2);
            split.Panel1.Controls.Add(left);
            split.Panel2.Controls.Add(right);
            root.Controls.Add(paths, 0, 0);
            root.Controls.Add(bar, 0, 1);
            root.Controls.Add(split, 0, 2);
            page.Controls.Add(root);
            tabs.TabPages.Add(page);
            EventHandler placeSplit = null;
            placeSplit = (s, e) =>
            {
                if (split.Width < 760) return;
                split.SplitterDistance = Math.Min(460, split.Width - 380);
                split.SizeChanged -= placeSplit;
            };
            split.SizeChanged += placeSplit;
            filter.TextChanged += (s, e) => Soft(delegate { ShowSyncMonsters(filter.Text); });
            syncFindBox.KeyDown += (s, e) => { if (e.KeyCode == Keys.Enter) { e.SuppressKeyPress = true; Safe(SyncFind); } };
            syncMonsterGrid.RowEnter += (s, e) => { if (syncBinding || e.RowIndex < 0 || e.RowIndex >= syncMonsterGrid.Rows.Count) return; var view = syncMonsterGrid.Rows[e.RowIndex].DataBoundItem as SourceMonsterView; if (view == null || ReferenceEquals(view, syncCurrent)) return; syncCurrent = view; ShowSyncLines(); };
            syncLineGrid.CellEndEdit += (s, e) => { if (e.RowIndex < 0) return; var row = syncLineGrid.Rows[e.RowIndex].DataBoundItem as SourceDropRow; Safe(delegate { syncEngine.RefreshRow(row); }); };
            syncRate.ValueChanged += (s, e) => { syncEngine.RateDivisor = (int)syncRate.Value; Soft(delegate { syncEngine.RefreshNotes(); }); };
            LoadSyncPaths();
        }

        void AddPath(TableLayoutPanel paths, int row, string label, TextBox box, Action browse)
        {
            paths.Controls.Add(new Label { Text = label, AutoSize = true, Margin = new Padding(3, 8, 6, 3) }, 0, row);
            box.Margin = new Padding(3, 3, 3, 3);
            paths.Controls.Add(box, 1, row);
            var button = new Button { Text = "浏览", AutoSize = true, Margin = new Padding(3) };
            button.Click += (s, e) => Safe(browse);
            paths.Controls.Add(button, 2, row);
        }

        void Browse(TextBox box, string title)
        {
            using (var dialog = new FolderBrowserDialog { Description = title })
            {
                if (Directory.Exists(box.Text)) dialog.SelectedPath = box.Text;
                if (dialog.ShowDialog(this) == DialogResult.OK) box.Text = dialog.SelectedPath;
            }
        }

        void LoadSyncPaths()
        {
            var remembered = Path.Combine(ToolDir, "source_sync_paths.txt");
            if (File.Exists(remembered))
            {
                var lines = File.ReadAllLines(remembered);
                if (lines.Length > 0) syncDropBox.Text = lines[0];
                if (lines.Length > 1) syncDataBox.Text = lines[1];
                if (lines.Length > 2) syncServerBox.Text = lines[2];
            }
            if (syncDropBox.Text.Length == 0)
            {
                var guess = @"D:\soft\AAAyongheng\start-learling-english\CYServer\Database\System\Npc数据\怪物爆率";
                if (Directory.Exists(guess)) syncDropBox.Text = guess;
            }
            if (syncDataBox.Text.Length == 0) syncDataBox.Text = SourceSyncEngine.InferDataRoot(syncDropBox.Text);
            if (syncServerBox.Text.Length == 0) syncServerBox.Text = rootBox.Text.Length > 0 ? rootBox.Text : @"D:\1.05\server-runtime-ws";
        }

        void RememberSyncPaths()
        {
            File.WriteAllLines(Path.Combine(ToolDir, "source_sync_paths.txt"), new[] { syncDropBox.Text, syncDataBox.Text, syncServerBox.Text });
        }

        void SyncLoad()
        {
            syncEngine.RateDivisor = (int)syncRate.Value;
            syncEngine.Load(syncDropBox.Text.Trim(), syncDataBox.Text.Trim(), syncServerBox.Text.Trim());
            RememberSyncPaths();
            if (syncDataBox.Text.Trim().Length == 0) syncDataBox.Text = syncEngine.DataRoot;
            ShowSyncMonsters("");
            int ready = syncEngine.Monsters.Count(view => view.Status == "可同步");
            syncState.Text = "已读取 " + syncEngine.Monsters.Count + " 条，其中 " + ready + " 只可以同步。改表格后可直接同步；点“保存当前TXT”才写回源服文件。";
            state.Text = syncState.Text;
        }

        void ShowSyncMonsters(string filter)
        {
            var list = syncEngine.Search(filter);
            syncBinding = true;
            try { syncMonsterGrid.DataSource = new BindingList<SourceMonsterView>(list); }
            finally { syncBinding = false; }
            if (list.Count > 0) { syncCurrent = list[0]; ShowSyncLines(); }
            else { syncCurrent = null; syncLineGrid.DataSource = null; }
        }

        void ShowSyncLines()
        {
            if (syncCurrent == null || syncCurrent.File == null) { syncLineGrid.DataSource = null; return; }
            syncLineGrid.DataSource = new BindingList<SourceDropRow>(syncCurrent.File.Rows);
            syncState.Text = syncCurrent.TargetId + "  " + syncCurrent.Name + "  →  " + syncCurrent.WsName + "  （" + syncCurrent.Status + "）" + (syncCurrent.CallText.Length > 0 ? "    并入：" + syncCurrent.CallText : "");
        }

        void SyncSaveTxt()
        {
            syncEngine.SaveFile(syncCurrent);
            syncCurrent.RefreshCount();
            syncEngine.RefreshNotes();
            syncState.Text = "已保存 " + syncCurrent.File.Path;
        }

        void SyncAddLine()
        {
            if (syncCurrent == null || syncCurrent.File == null) throw new Exception("请先选中一份爆率。");
            syncCurrent.File.Rows.Add(new SourceDropRow { Denom = 100, Min = 1, Max = 1, Item = "" });
            ShowSyncLines();
            syncCurrent.RefreshCount();
        }

        void SyncDeleteLine()
        {
            if (syncCurrent == null || syncCurrent.File == null || syncLineGrid.CurrentRow == null) return;
            var row = syncLineGrid.CurrentRow.DataBoundItem as SourceDropRow;
            if (row != null) syncCurrent.File.Rows.Remove(row);
            ShowSyncLines();
            syncCurrent.RefreshCount();
        }

        void SyncLocate()
        {
            var found = syncEngine.Find(syncFindBox.Text);
            if (found == null) throw new Exception("没有找到：" + syncFindBox.Text);
            ShowSyncMonsters(syncFindBox.Text);
            syncCurrent = found;
            for (int i = 0; i < syncMonsterGrid.Rows.Count; i++) if (ReferenceEquals(syncMonsterGrid.Rows[i].DataBoundItem, found)) { syncMonsterGrid.CurrentCell = syncMonsterGrid.Rows[i].Cells[0]; break; }
            ShowSyncLines();
        }

        void SyncFind()
        {
            SyncLocate();
            SyncCurrent();
        }

        void SyncCurrent()
        {
            if (syncCurrent == null) throw new Exception("请先选中怪物。");
            if (syncCurrent.Status != "可同步") throw new Exception(syncCurrent.Name + " 现在是“" + syncCurrent.Status + "”，不能同步。");
            RunSync(new List<SourceMonsterView> { syncCurrent }, "同步 " + syncCurrent.Name + " 到目标服？几率降低 " + (int)syncRate.Value + " 倍。会先备份两张掉落表。");
        }

        void SyncAll()
        {
            int ready = syncEngine.Monsters.Count(view => view.Status == "可同步");
            RunSync(null, "把 " + ready + " 只可同步怪物写入目标服？几率降低 " + (int)syncRate.Value + " 倍。会先备份两张掉落表。");
        }

        void RunSync(IList<SourceMonsterView> selected, string confirm)
        {
            if (syncEngine.Monsters.Count == 0) SyncLoad();
            syncEngine.RateDivisor = (int)syncRate.Value;
            syncEngine.ServerRoot = syncServerBox.Text.Trim();
            if (Msg.Ask(this, confirm + "\r\n目标：" + syncEngine.ServerRoot + "\r\n游戏服如果正在运行，重启后才生效。", "同步爆率") != DialogResult.Yes) return;
            var text = syncEngine.Apply(selected);
            syncState.Text = text.Replace("\r\n", " ");
            state.Text = "源服爆率已写入目标服。";
            Msg.Info(this, text, "同步完成");
        }
    }
}

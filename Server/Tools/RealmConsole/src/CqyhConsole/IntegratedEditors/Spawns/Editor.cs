#nullable disable
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Windows.Forms;

namespace SpawnPositions
{
    public static class EditorVersion { public const string Value = "1.1"; }

    public static class Files
    {
        public static Encoding Utf8 = new UTF8Encoding(false);
        public static string Hash(byte[] b) { using (var h = SHA256.Create()) return BitConverter.ToString(h.ComputeHash(b)).Replace("-", ""); }
        public static string HashFile(string p) { return File.Exists(p) ? Hash(File.ReadAllBytes(p)) : "missing"; }
        public static string Decode(byte[] b)
        {
            if (b.Length > 1 && b[0] == 255 && b[1] == 254) return Encoding.Unicode.GetString(b, 2, b.Length - 2);
            if (b.Length > 1 && b[0] == 254 && b[1] == 255) return Encoding.BigEndianUnicode.GetString(b, 2, b.Length - 2);
            try { return new UTF8Encoding(false, true).GetString(b).TrimStart('\ufeff'); }
            catch (DecoderFallbackException) { return Encoding.GetEncoding(936).GetString(b); }
        }
        public static void Atomic(string p, byte[] b)
        {
            Directory.CreateDirectory(Path.GetDirectoryName(p));
            string tmp = p + ".spawn-edit-" + Guid.NewGuid().ToString("N");
            FileAttributes? attrs = File.Exists(p) ? (FileAttributes?)File.GetAttributes(p) : null;
            try
            {
                File.WriteAllBytes(tmp, b);
                if (attrs.HasValue) { File.SetAttributes(p, attrs.Value & ~FileAttributes.ReadOnly); File.Replace(tmp, p, null); }
                else File.Move(tmp, p);
            }
            finally
            {
                if (File.Exists(tmp)) File.Delete(tmp);
                if (attrs.HasValue && File.Exists(p)) File.SetAttributes(p, attrs.Value);
            }
        }
    }

    public class Table
    {
        public string Path;
        public string[] Header;
        public List<string[]> Rows = new List<string[]>();
        public static Table Load(string path) { return FromText(path, Files.Decode(File.ReadAllBytes(path))); }
        public static Table FromText(string path, string text)
        {
            var t = new Table { Path = path };
            var lines = text.Replace("\r\n", "\n").Split('\n').ToList();
            if (lines.Count > 0 && lines[lines.Count - 1].Length == 0) lines.RemoveAt(lines.Count - 1);
            if (lines.Count == 0) throw new Exception("表格为空：" + path);
            t.Header = lines[0].Split('\t');
            foreach (var line in lines.Skip(1)) t.Rows.Add(line.Split('\t'));
            return t;
        }
        public int Col(string key) { int n = Array.IndexOf(Header, key); if (n < 0) throw new Exception(System.IO.Path.GetFileName(Path) + " 缺少字段 " + key); return n; }
        public string Get(string[] row, string key) { int n = Col(key); return n < row.Length ? row[n] : ""; }
    }

    public class Pos
    {
        public int Scene, X, Y, Z, Range;
        public Pos Clone() { return new Pos { Scene = Scene, X = X, Y = Y, Z = Z, Range = Range }; }
    }

    public class SpawnEntry
    {
        public bool Closed;
        public List<int> NpcIds = new List<int>();
        public int Count;
        public string Time = "0";
        public List<Pos> Positions = new List<Pos>();
        public string Leading, OriginalText;
        public bool Edited, IsNew, Deleted;
        public int Index;

        public void Parse(string text)
        {
            OriginalText = text;
            Closed = Regex.IsMatch(text, @"closed\s*=\s*true");
            var npc = Regex.Match(text, @"npc\s*=\s*\{([^}]*)\}");
            if (npc.Success) foreach (Match n in Regex.Matches(npc.Groups[1].Value, @"\d+")) NpcIds.Add(Int32.Parse(n.Value));
            var count = Regex.Match(text, @"count\s*=\s*(\d+)");
            Count = count.Success ? Int32.Parse(count.Groups[1].Value) : 0;
            var time = Regex.Match(text, @"time\s*=\s*'([^']*)'");
            Time = time.Success ? time.Groups[1].Value : "0";
            var pos = Regex.Match(text, @"pos\s*=\s*\{");
            if (!pos.Success) return;
            int open = text.IndexOf('{', pos.Index + pos.Length - 1);
            int close = Lua.FindMatching(text, open);
            string body = text.Substring(open + 1, close - open - 1);
            foreach (Match p in Regex.Matches(body, @"\{[^{}]*\}"))
            {
                string inner = p.Value;
                var q = new Pos();
                q.Scene = Value(inner, "scene"); q.X = Value(inner, "x"); q.Y = Value(inner, "y");
                q.Z = Value(inner, "z"); q.Range = Value(inner, "range");
                Positions.Add(q);
            }
        }

        static int Value(string text, string key)
        {
            var m = Regex.Match(text, key + @"\s*=\s*(-?\d+)");
            return m.Success ? Int32.Parse(m.Groups[1].Value) : 0;
        }

        public string Render(string nl)
        {
            var sb = new StringBuilder();
            sb.Append("{ closed = ").Append(Closed ? "true" : "false");
            sb.Append(", npc = { ").Append(String.Join(", ", NpcIds.ToArray())).Append(" }");
            sb.Append(", count = ").Append(Count);
            sb.Append(", time = '").Append(Time).Append("', pos = {").Append(nl);
            foreach (var p in Positions)
                sb.Append("\t{ scene = ").Append(p.Scene).Append(", x = ").Append(p.X).Append(", y = ").Append(p.Y)
                  .Append(", z = ").Append(p.Z).Append(", range = ").Append(p.Range).Append(" },").Append(nl);
            sb.Append("\t}},");
            return sb.ToString();
        }

        public SpawnEntry Clone()
        {
            var e = new SpawnEntry { Closed = Closed, Count = Count, Time = Time, Edited = true };
            e.NpcIds.AddRange(NpcIds);
            foreach (var p in Positions) e.Positions.Add(p.Clone());
            return e;
        }
    }

    public class Segment
    {
        public string Leading, Text;
        public SpawnEntry Entry;
        public bool Deleted, IsNew;
    }

    public class SceneInfo { public int ID; public string Name, Export; }
    public class SaveFile { public string Path, Hash, Label; public byte[] Data; }

    public static class Lua
    {
        public static int FindMatching(string s, int open)
        {
            int depth = 0, i = open, len = s.Length;
            while (i < len)
            {
                char c = s[i];
                if (c == '-' && i + 1 < len && s[i + 1] == '-')
                {
                    if (i + 3 < len && s[i + 2] == '[' && s[i + 3] == '[')
                    {
                        int j = s.IndexOf("]]", i + 4, StringComparison.Ordinal);
                        if (j < 0) throw new Exception("Lua 脚本中有未闭合的块注释。");
                        i = j + 2; continue;
                    }
                    int k = s.IndexOf('\n', i);
                    i = k < 0 ? len : k + 1; continue;
                }
                if (c == '\'' || c == '"')
                {
                    char q = c; i++;
                    while (i < len && s[i] != q) i += (s[i] == '\\' && i + 1 < len) ? 2 : 1;
                    i++; continue;
                }
                if (c == '{') { depth++; i++; continue; }
                if (c == '}') { depth--; if (depth == 0) return i; i++; continue; }
                i++;
            }
            throw new Exception("Lua 脚本中有未闭合的 SPAWN_NPC 表。");
        }

        public static void SplitTable(string text, out string prefix, out string body, out string suffix)
        {
            int at = text.IndexOf("SPAWN_NPC", StringComparison.Ordinal);
            if (at < 0) throw new Exception("找不到 SPAWN_NPC 定义。");
            int open = text.IndexOf('{', at);
            if (open < 0) throw new Exception("SPAWN_NPC 后面找不到 '{'。");
            int close = FindMatching(text, open);
            prefix = text.Substring(0, open + 1);
            body = text.Substring(open + 1, close - open - 1);
            suffix = text.Substring(close);
        }
    }

    public class Model
    {
        public string Root, ScriptPath, Prefix, Suffix, Trailing, Text, OriginalHash, Newline = "\r\n";
        public bool HasPreamble;
        public List<Segment> Segments = new List<Segment>();
        public Dictionary<int, string> NpcNames = new Dictionary<int, string>();
        public Dictionary<int, SceneInfo> Scenes = new Dictionary<int, SceneInfo>();
        public HashSet<int> ValidTemplates = new HashSet<int>();

        public bool Dirty { get { return Segments.Any(s => !s.Deleted && (s.Entry.Edited || s.IsNew)) || Segments.Any(s => s.Deleted); } }
        public int ActiveCount { get { return Segments.Count(s => !s.Deleted); } }

        public void ReadNames(string text)
        {
            foreach (var line in text.Split('\n'))
            {
                var p = line.TrimEnd('\r').Split('\t');
                int id;
                if (p.Length >= 2 && Int32.TryParse(p[0], out id) && id > 0 && !String.IsNullOrWhiteSpace(p[1])) NpcNames[id] = p[1];
            }
        }

        public string NameOf(int id) { string n; return NpcNames.TryGetValue(id, out n) ? n : "[未映射]"; }
        public string SceneName(int id) { SceneInfo s; return Scenes.TryGetValue(id, out s) ? s.Name : "[未知地图]"; }

        public void Load(string root)
        {
            Root = Path.GetFullPath(root);
            ScriptPath = Path.Combine(Root, "commonconfig", "script", "activity", "spawn_npc.lua");
            byte[] bytes = File.ReadAllBytes(ScriptPath);
            OriginalHash = Files.Hash(bytes);
            HasPreamble = bytes.Length > 2 && bytes[0] == 239 && bytes[1] == 187 && bytes[2] == 191;
            Text = Files.Decode(bytes);
            Newline = Text.Contains("\r\n") ? "\r\n" : "\n";
            string prefix, body, suffix;
            Lua.SplitTable(Text, out prefix, out body, out suffix);
            Prefix = prefix; Suffix = suffix;
            Segments.Clear();
            int i = 0, last = 0, depth = 0, start = -1, len = body.Length;
            while (i < len)
            {
                char c = body[i];
                if (c == '-' && i + 1 < len && body[i + 1] == '-')
                {
                    if (i + 3 < len && body[i + 2] == '[' && body[i + 3] == '[')
                    {
                        int j = body.IndexOf("]]", i + 4, StringComparison.Ordinal);
                        i = j < 0 ? len : j + 2; continue;
                    }
                    int k = body.IndexOf('\n', i);
                    i = k < 0 ? len : k + 1; continue;
                }
                if (c == '\'' || c == '"')
                {
                    char q = c; i++;
                    while (i < len && body[i] != q) i += (body[i] == '\\' && i + 1 < len) ? 2 : 1;
                    i++; continue;
                }
                if (c == '{')
                {
                    if (depth == 0) start = i;
                    depth++; i++; continue;
                }
                if (c == '}')
                {
                    depth--;
                    if (depth == 0 && start >= 0)
                    {
                        int after = i + 1;
                        int j = after;
                        while (j < len && (body[j] == ' ' || body[j] == '\t')) j++;
                        if (j < len && body[j] == ',') after = j + 1;
                        var e = new SpawnEntry();
                        e.Parse(body.Substring(start, after - start));
                        e.Index = Segments.Count + 1;
                        Segments.Add(new Segment { Leading = body.Substring(last, start - last), Text = body.Substring(start, after - start), Entry = e });
                        last = after; start = -1; i = after; continue;
                    }
                    i++; continue;
                }
                i++;
            }
            Trailing = body.Substring(last);

            string folder = Path.Combine(Root, "commonconfig", "setting");
            string npcPath = Path.Combine(folder, "npc.txt");
            if (File.Exists(npcPath))
            {
                var npc = Table.Load(npcPath);
                foreach (var row in npc.Rows)
                {
                    int id;
                    if (Int32.TryParse(npc.Get(row, "TemplateID"), out id) && id > 0) ValidTemplates.Add(id);
                }
            }
            string scenePath = Path.Combine(folder, "scene.txt");
            if (File.Exists(scenePath))
            {
                var scene = Table.Load(scenePath);
                foreach (var row in scene.Rows)
                {
                    int id;
                    if (!Int32.TryParse(scene.Get(row, "SceneID"), out id) || id <= 0) continue;
                    Scenes[id] = new SceneInfo { ID = id, Name = scene.Get(row, "MapDisplayName"), Export = scene.Get(row, "ExportMapName") };
                }
            }
            if (Segments.Count == 0) throw new Exception("spawn_npc.lua 中没有解析到可编辑的刷新条目（可能全部在块注释中）。");
        }

        public SpawnEntry AddEntry()
        {
            var e = new SpawnEntry { Closed = false, Count = 1, Time = "0", Edited = true, IsNew = true };
            int first = ValidTemplates.Contains(5287) ? 5287 : (ValidTemplates.Count > 0 ? ValidTemplates.First() : 0);
            if (first > 0) e.NpcIds.Add(first);
            int scene = Scenes.ContainsKey(147) ? 147 : (Scenes.Count > 0 ? Scenes.First().Key : 0);
            e.Positions.Add(new Pos { Scene = scene, X = 39000, Y = 55300, Z = 5000, Range = 0 });
            e.Index = ActiveCount + 1;
            var seg = new Segment
            {
                Leading = Newline + "\t--******************* 新增刷新点 - 模板 " + (first > 0 ? first.ToString() : "待填写") + Newline + "\t",
                Text = "", Entry = e, IsNew = true
            };
            Segments.Add(seg);
            return e;
        }

        public SpawnEntry Duplicate(SpawnEntry source)
        {
            var e = source.Clone();
            e.Index = ActiveCount + 1;
            var seg = new Segment
            {
                Leading = Newline + "\t--******************* 复制自条目 " + source.Index + Newline + "\t",
                Text = "", Entry = e, IsNew = true
            };
            Segments.Add(seg);
            return e;
        }

        public static bool ValidTime(string time)
        {
            if (time == "0") return true;
            return Regex.IsMatch(time, @"^\d{1,4}-\d{1,2}-\d{1,2}\s+\d{1,2}:\d{1,2}:\d{1,2}\s+\d+\s+\d+$");
        }

        public void Validate()
        {
            foreach (var s in Segments.Where(s => !s.Deleted && (s.Entry.Edited || s.IsNew)))
            {
                var e = s.Entry;
                if (e.NpcIds.Count == 0) throw new Exception("条目 " + e.Index + " 尚未填写 NPC 模板ID。");
                foreach (int id in e.NpcIds)
                    if (id <= 0 || (ValidTemplates.Count > 0 && !ValidTemplates.Contains(id)))
                        throw new Exception("条目 " + e.Index + " 的模板ID " + id + " 在 npc.txt 中不存在。");
                if (e.Count < 1 || e.Count > 1000) throw new Exception("条目 " + e.Index + " 的数量须在 1~1000 之间。");
                if (!ValidTime(e.Time)) throw new Exception("条目 " + e.Index + " 的时间格式无效。应为 '0' 或 'YYYY-MM-DD HH:MM:SS 间隔秒 重复次数'。");
                if (e.Positions.Count == 0) throw new Exception("条目 " + e.Index + " 至少需要一个坐标点。");
                foreach (var p in e.Positions)
                {
                    if (p.Scene <= 0 || (Scenes.Count > 0 && !Scenes.ContainsKey(p.Scene))) throw new Exception("条目 " + e.Index + " 的地图ID " + p.Scene + " 在 scene.txt 中不存在。");
                    if (p.X < 0 || p.Y < 0 || p.Z < 0 || p.Range < 0) throw new Exception("条目 " + e.Index + " 的坐标与半径不能为负数。");
                }
            }
        }

        byte[] Encode(string text)
        {
            if (HasPreamble) return new byte[] { 239, 187, 191 }.Concat(Files.Utf8.GetBytes(text)).ToArray();
            return Files.Utf8.GetBytes(text);
        }

        public List<SaveFile> Plan()
        {
            Validate();
            var body = new StringBuilder();
            foreach (var s in Segments)
            {
                if (s.Deleted) continue;
                body.Append(s.Leading);
                if (s.IsNew || s.Entry.Edited) body.Append(s.Entry.Render(Newline));
                else body.Append(s.Text);
            }
            body.Append(Trailing);
            string newText = Prefix + body.ToString() + Suffix;
            var files = new List<SaveFile>();
            if (newText == Text) return files;
            byte[] data = Encode(newText);
            if (Files.Hash(data) == OriginalHash) return files;
            files.Add(new SaveFile { Path = ScriptPath, Hash = OriginalHash, Data = data, Label = "怪物/NPC 刷新点 spawn_npc.lua" });
            return files;
        }

        public static void EnsureStopped(string root)
        {
            foreach (string n in new[] { "gameserver64", "gameserver64_d", "gmserver64", "gmserver64_d" })
                foreach (var p in Process.GetProcessesByName(n))
                    using (p)
                    {
                        string exe;
                        try { exe = p.MainModule.FileName; }
                        catch { throw new Exception("无法核对进程 " + n + " 路径，请先关闭它或以管理员身份运行。"); }
                        if (exe.StartsWith(Path.GetFullPath(root).TrimEnd('\\') + "\\", StringComparison.OrdinalIgnoreCase))
                            throw new Exception("请先停止该目录下的 " + n + "，再保存配置；工具不会自动停服。");
                    }
        }

        public string Save(bool checkProcesses)
        {
            var plan = Plan();
            if (plan.Count == 0) return "";
            if (checkProcesses) EnsureStopped(Root);
            foreach (var f in plan) if (Files.HashFile(f.Path) != f.Hash) throw new Exception("文件被其他程序修改，请保留当前修改记录并重新加载：" + f.Path);
            string backup = Path.Combine(Root, "SpawnEditorBackups", DateTime.Now.ToString("yyyyMMdd-HHmmss-fff") + "-" + Guid.NewGuid().ToString("N").Substring(0, 5));
            Directory.CreateDirectory(backup);
            var originals = plan.ToDictionary(f => f.Path, f => File.ReadAllBytes(f.Path));
            foreach (var f in plan)
            {
                File.WriteAllBytes(Path.Combine(backup, Path.GetFileName(f.Path)), originals[f.Path]);
                if (Files.HashFile(f.Path) != f.Hash) throw new Exception("备份期间文件发生变化，尚未写入：" + f.Path);
            }
            var touched = new List<SaveFile>();
            try
            {
                foreach (var f in plan) { touched.Add(f); Files.Atomic(f.Path, f.Data); }
                File.WriteAllLines(Path.Combine(backup, "说明.txt"), plan.Select(f => f.Path + "\t旧SHA256=" + f.Hash + "\t新SHA256=" + Files.Hash(f.Data)), Files.Utf8);
            }
            catch (Exception ex)
            {
                var errors = new List<string>();
                foreach (var f in touched.AsEnumerable().Reverse())
                    try { if (Files.HashFile(f.Path) != Files.Hash(originals[f.Path])) Files.Atomic(f.Path, originals[f.Path]); }
                    catch (Exception e) { errors.Add(e.Message); }
                throw new Exception("保存失败：" + ex.Message + (errors.Count == 0 ? "；已回滚本次写入。" : "；部分恢复失败：" + String.Join("；", errors)) + "\r\n备份：" + backup);
            }
            Load(Root);
            return backup;
        }
    }

    public class EntryView
    {
        public SpawnEntry Entry;
        public int No { get { return Entry.Index; } }
        public string Ids { get { return String.Join(",", Entry.NpcIds.ToArray()); } }
        public string Names { get { return String.Join(" / ", Entry.NpcIds.Select(id => ModelName(id)).ToArray()); } }
        static string ModelName(int id)
        {
            string n;
            return CurrentNames == null || !CurrentNames.TryGetValue(id, out n) ? id.ToString() : n;
        }
        public static Dictionary<int, string> CurrentNames;
        public int Count { get { return Entry.Count; } }
        public string Time { get { return Entry.Time; } }
        public string Positions { get { return String.Join(" ; ", Entry.Positions.Select(p => p.Scene + "@" + p.X + "," + p.Y).ToArray()); } }
        public string Status { get { return Entry.Closed ? "停用" : "启用"; } }
    }

    public class EditorForm : Form
    {
        TextBox rootBox = new TextBox { Width = 420 }, search = new TextBox { Width = 200 };
        TextBox idsBox = new TextBox { Width = 230 }, countBox = new TextBox { Width = 70 }, timeBox = new TextBox { Width = 360 };
        CheckBox enabled = new CheckBox { Text = "启用（closed=false）", AutoSize = true };
        DataGridView entries = Grid(), posGrid = Grid();
        BindingList<Pos> positions = new BindingList<Pos>();
        Label state = new Label { Dock = DockStyle.Bottom, Height = 34, Padding = new Padding(8) };
        Label hint = new Label { AutoSize = true, MaximumSize = new Size(820, 0), ForeColor = Color.DarkSlateGray, Padding = new Padding(5) };
        Model model = new Model();
        bool binding;
        SpawnEntry current;

        static DataGridView Grid()
        {
            return new DataGridView
            {
                Dock = DockStyle.Fill, AutoGenerateColumns = false, AllowUserToAddRows = false,
                AllowUserToDeleteRows = false, SelectionMode = DataGridViewSelectionMode.FullRowSelect,
                MultiSelect = false, RowHeadersVisible = false, BackgroundColor = Color.White,
                AutoSizeColumnsMode = DataGridViewAutoSizeColumnsMode.Fill
            };
        }

        public EditorForm(string selectedRoot = null)
        {
            Text = "传永 · 怪物/NPC 刷新位置编辑器 v" + EditorVersion.Value;
            Size = new Size(1300, 860); MinimumSize = new Size(1080, 700);
            StartPosition = FormStartPosition.CenterScreen; Font = new Font("Microsoft YaHei UI", 9);
            AutoScaleMode = AutoScaleMode.Dpi;
            EntryView.CurrentNames = null;
            var top = new FlowLayoutPanel { Dock = DockStyle.Top, AutoSize = true, Padding = new Padding(7) };
            top.Controls.Add(new Label { Text = "服务端目录", AutoSize = true, Margin = new Padding(2, 8, 2, 0) });
            top.Controls.Add(rootBox);
            Btn(top, "选择目录", () => { using (var d = new FolderBrowserDialog()) if (d.ShowDialog() == DialogResult.OK) rootBox.Text = d.SelectedPath; });
            Btn(top, "加载", LoadData); Btn(top, "新增刷新点", AddEntry); Btn(top, "复制当前条目", DuplicateEntry);
            Btn(top, "删除当前条目", DeleteEntry); Btn(top, "预览修改", Preview); Btn(top, "备份并保存", Save);
            Btn(top, "使用说明", () => MessageBox.Show(this, Help, "使用说明"));
            var split = new SplitContainer { Size = new Size(1280, 760), Dock = DockStyle.Fill, SplitterDistance = 560, FixedPanel = FixedPanel.Panel1, Panel1MinSize = 400, Panel2MinSize = 560 };
            var filter = new FlowLayoutPanel { Dock = DockStyle.Top, Height = 52 };
            filter.Controls.Add(new Label { Text = "搜索 ID / 名称 / 地图 / 坐标", AutoSize = true }); filter.Controls.Add(search);
            split.Panel1.Controls.Add(entries); split.Panel1.Controls.Add(filter);
            Columns(entries, new[] { "No", "Ids", "Names", "Count", "Time", "Positions", "Status" }, new[] { "序号", "模板ID", "名称", "数量", "刷新时间", "坐标点", "状态" }, new[] { true, true, true, true, true, true, true });
            entries.Columns[5].FillWeight = 170;

            var right = new TableLayoutPanel { Dock = DockStyle.Fill, RowCount = 4, ColumnCount = 1, Padding = new Padding(4) };
            right.RowStyles.Add(new RowStyle(SizeType.Absolute, 42));
            right.RowStyles.Add(new RowStyle(SizeType.Absolute, 78));
            right.RowStyles.Add(new RowStyle(SizeType.Percent, 100));
            right.RowStyles.Add(new RowStyle(SizeType.Absolute, 92));
            right.Controls.Add(enabled, 0, 0);
            var fields = new FlowLayoutPanel { Dock = DockStyle.Fill, AutoSize = true };
            fields.Controls.Add(new Label { Text = "NPC 模板ID（逗号分隔）", AutoSize = true, Margin = new Padding(2, 8, 2, 0) });
            fields.Controls.Add(idsBox);
            Btn(fields, "选择NPC", PickNpc);
            fields.SetFlowBreak(idsBox, true);
            fields.Controls.Add(new Label { Text = "数量", AutoSize = true, Margin = new Padding(2, 8, 2, 0) });
            fields.Controls.Add(countBox);
            fields.Controls.Add(new Label { Text = "时间（'0'=常驻，或 起始时间 间隔秒 次数）", AutoSize = true, Margin = new Padding(2, 8, 2, 0) });
            fields.Controls.Add(timeBox);
            right.Controls.Add(fields, 0, 1);

            var posPanel = new TableLayoutPanel { Dock = DockStyle.Fill, RowCount = 2, ColumnCount = 1 };
            posPanel.RowStyles.Add(new RowStyle(SizeType.Absolute, 38));
            posPanel.RowStyles.Add(new RowStyle(SizeType.Percent, 100));
            var posTools = new FlowLayoutPanel { Dock = DockStyle.Fill };
            Btn(posTools, "添加坐标行", AddPos); Btn(posTools, "删除坐标行", DeletePos); Btn(posTools, "从地图列表选择", PickScene);
            posPanel.Controls.Add(posTools, 0, 0); posPanel.Controls.Add(posGrid, 0, 1);
            Columns(posGrid, new[] { "Scene", "X", "Y", "Z", "Range" }, new[] { "地图ID", "X", "Y", "Z", "随机半径" }, new[] { false, false, false, false, false });
            posGrid.Columns.Add(new DataGridViewTextBoxColumn { Name = "MapName", HeaderText = "地图名称", ReadOnly = true, FillWeight = 120, SortMode = DataGridViewColumnSortMode.NotSortable });
            posGrid.CellFormatting += (s, e) => { if (e.RowIndex < 0 || e.ColumnIndex != 5) return; var p = posGrid.Rows[e.RowIndex].DataBoundItem as Pos; if (p != null) { e.Value = model.SceneName(p.Scene); e.FormattingApplied = true; } };
            right.Controls.Add(posPanel, 0, 2);
            right.Controls.Add(hint, 0, 3);
            split.Panel2.Controls.Add(right);
            Controls.Add(split); Controls.Add(top); Controls.Add(state);

            entries.SelectionChanged += (s, e) => { if (binding) return; Commit(); SelectEntry(); };
            search.TextChanged += (s, e) => RefreshEntries();
            enabled.CheckedChanged += (s, e) => { if (binding || current == null) return; current.Closed = !enabled.Checked; Mark(); };
            idsBox.TextChanged += (s, e) => { if (binding || current == null) return; current.NpcIds = ParseIds(idsBox.Text); Mark(); };
            countBox.TextChanged += (s, e) => { if (binding || current == null) return; int n; current.Count = Int32.TryParse(countBox.Text, out n) ? n : 0; Mark(); };
            timeBox.TextChanged += (s, e) => { if (binding || current == null) return; current.Time = timeBox.Text.Trim(); Mark(); };
            posGrid.CellValueChanged += (s, e) => { if (binding || e.RowIndex < 0 || current == null) return; Mark(); posGrid.Invalidate(); };
            foreach (var g in new[] { posGrid }) g.DataError += (s, e) => { e.ThrowException = false; MessageBox.Show(this, "坐标与半径请输入整数。"); e.Cancel = true; };
            FormClosing += (s, e) => { Commit(); if (model.Dirty && MessageBox.Show("有未保存的修改，直接退出？", "未保存", MessageBoxButtons.YesNo) != DialogResult.Yes) e.Cancel = true; };
            string dir = AppDomain.CurrentDomain.BaseDirectory;
            for (int i = 0; i < 5 && dir != null; i++, dir = Path.GetDirectoryName(dir.TrimEnd('\\')))
                if (File.Exists(Path.Combine(dir, "commonconfig/script/activity/spawn_npc.lua"))) { rootBox.Text = dir; break; }
            if (!String.IsNullOrWhiteSpace(selectedRoot)) rootBox.Text = selectedRoot;
            Shown += (s, e) => { if (rootBox.Text.Length > 0) Safe(LoadData); else state.Text = "请选择服务端根目录（含 commonconfig 文件夹）。"; };
        }

        static void Columns(DataGridView g, string[] names, string[] labels, bool[] read)
        {
            for (int i = 0; i < names.Length; i++)
                g.Columns.Add(new DataGridViewTextBoxColumn { DataPropertyName = names[i], HeaderText = labels[i], ReadOnly = read[i], SortMode = DataGridViewColumnSortMode.NotSortable });
        }
        void Btn(FlowLayoutPanel p, string text, Action a) { var b = new Button { Text = text, AutoSize = true, Height = 30, Margin = new Padding(3) }; b.Click += (s, e) => Safe(a); p.Controls.Add(b); }
        void Safe(Action a) { try { a(); } catch (Exception ex) { MessageBox.Show(this, ex.Message, "操作未完成", MessageBoxButtons.OK, MessageBoxIcon.Warning); } }
        void Commit()
        {
            if (!posGrid.EndEdit() || !entries.EndEdit()) throw new Exception("当前单元格的输入无效，请先修正再继续。");
            if (posGrid.DataSource != null) BindingContext[posGrid.DataSource].EndCurrentEdit();
            if (entries.DataSource != null) BindingContext[entries.DataSource].EndCurrentEdit();
        }
        static List<int> ParseIds(string text)
        {
            var result = new List<int>();
            foreach (Match m in Regex.Matches(text ?? "", @"\d+"))
            {
                int n = Int32.Parse(m.Value);
                if (!result.Contains(n)) result.Add(n);
            }
            return result;
        }
        void Status() { state.Text = (model.Dirty ? "有未保存修改 · " : "") + (model.Root ?? "") + "  刷新条目 " + model.ActiveCount + (current == null ? "" : " · 当前 " + current.Index); }
        void Mark() { if (current != null) current.Edited = true; RefreshEntries(); Status(); }
        void LoadData()
        {
            if (model.Dirty && MessageBox.Show("重新加载将放弃未保存的修改，继续？", "重新加载", MessageBoxButtons.YesNo) != DialogResult.Yes) return;
            var m = new Model();
            using (var s = Assembly.GetExecutingAssembly().GetManifestResourceStream("npc.names"))
            using (var r = new StreamReader(s)) m.ReadNames(r.ReadToEnd());
            string names = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "npc_names.tsv");
            if (File.Exists(names)) m.ReadNames(Files.Decode(File.ReadAllBytes(names)));
            m.Load(rootBox.Text.Trim());
            model = m; EntryView.CurrentNames = m.NpcNames; current = null;
            positions.Clear(); posGrid.DataSource = null;
            RefreshEntries(); hint.Text = "脚本中的 --[[ ... ]] 块注释会原样保留；未修改的条目保持原样，只重写改动条目。"; Status();
        }
        void RefreshEntries()
        {
            if (model.Segments.Count == 0) return;
            string q = (search.Text ?? "").Trim();
            var list = model.Segments.Where(s => !s.Deleted).Select(s => new EntryView { Entry = s.Entry })
                .Where(v => q.Length == 0 || (v.Ids + " " + v.Names + " " + v.Positions + " " + v.Time).IndexOf(q, StringComparison.OrdinalIgnoreCase) >= 0)
                .OrderBy(v => v.No).ToList();
            bool old = binding; binding = true; entries.DataSource = list; binding = old;
            if (current != null && !list.Any(v => v.Entry == current)) current = null;
            Status();
        }
        void SelectEntry()
        {
            current = entries.CurrentRow == null ? null : ((EntryView)entries.CurrentRow.DataBoundItem).Entry;
            binding = true;
            if (current == null)
            {
                enabled.Checked = false; idsBox.Text = ""; countBox.Text = ""; timeBox.Text = "";
                positions.Clear(); posGrid.DataSource = null;
            }
            else
            {
                enabled.Checked = !current.Closed;
                idsBox.Text = String.Join(", ", current.NpcIds.ToArray());
                countBox.Text = current.Count.ToString();
                timeBox.Text = current.Time;
                positions.Clear();
                foreach (var p in current.Positions) positions.Add(p);
                posGrid.DataSource = positions;
            }
            binding = false; Status();
        }
        void AddEntry() { Commit(); current = model.AddEntry(); RefreshEntries(); SelectEntry(); MessageBox.Show(this, "已新增刷新点（仅内存状态）。请填写 NPC 模板ID 与坐标后用「备份并保存」写入脚本。", "新增"); }
        void DuplicateEntry() { Commit(); if (current == null) throw new Exception("请先选择要复制的条目。"); current = model.Duplicate(current); RefreshEntries(); SelectEntry(); }
        void DeleteEntry() { Commit(); if (current == null) throw new Exception("请先选择条目。"); var seg = model.Segments.First(s => s.Entry == current); seg.Deleted = true; current = null; positions.Clear(); posGrid.DataSource = null; RefreshEntries(); MessageBox.Show(this, "已标记删除，保存后生效。脚本中的注释会保留。", "删除"); }
        void AddPos() { Commit(); if (current == null) throw new Exception("请先选择条目。"); int scene = model.Scenes.Count > 0 ? model.Scenes.First().Key : 0; current.Positions.Add(new Pos { Scene = scene, X = 0, Y = 0, Z = 5000, Range = 0 }); positions.Add(current.Positions[current.Positions.Count - 1]); Mark(); posGrid.CurrentCell = posGrid.Rows[posGrid.Rows.Count - 1].Cells[0]; }
        void DeletePos() { Commit(); if (current == null || posGrid.CurrentRow == null) throw new Exception("请先选择坐标行。"); var p = posGrid.CurrentRow.DataBoundItem as Pos; if (p == null) return; current.Positions.Remove(p); positions.Remove(p); Mark(); }
        void PickNpc()
        {
            Commit();
            using (var d = new NpcPicker(model))
            {
                if (d.ShowDialog(this) != DialogResult.OK) return;
                idsBox.Text = d.SelectedId.ToString();
                current.NpcIds = ParseIds(idsBox.Text); Mark();
            }
        }
        void PickScene()
        {
            Commit();
            if (current == null || current.Positions.Count == 0) throw new Exception("请先选择条目并确保至少有一个坐标行。");
            using (var d = new ScenePicker(model))
            {
                if (d.ShowDialog(this) != DialogResult.OK) return;
                var p = posGrid.CurrentRow == null ? current.Positions[0] : posGrid.CurrentRow.DataBoundItem as Pos;
                if (p == null) p = current.Positions[0];
                p.Scene = d.SelectedId;
                posGrid.Invalidate(); Mark();
            }
        }
        void Preview()
        {
            Commit();
            var plan = model.Plan();
            var lines = new List<string>();
            foreach (var s in model.Segments.Where(s => s.Deleted)) lines.Add("删除条目 " + s.Entry.Index + "：" + String.Join(",", s.Entry.NpcIds.ToArray()));
            foreach (var s in model.Segments.Where(s => s.IsNew)) lines.Add("新增条目：NPC " + String.Join(",", s.Entry.NpcIds.ToArray()) + " · " + s.Entry.Positions.Count + " 个坐标");
            foreach (var s in model.Segments.Where(s => !s.Deleted && !s.IsNew && s.Entry.Edited)) lines.Add("修改条目 " + s.Entry.Index + "：" + s.Entry.Render(" ").Substring(0, Math.Min(150, s.Entry.Render(" ").Length)));
            MessageBox.Show(this, String.Join("\r\n", lines.Take(30)) + (lines.Count > 30 ? "\r\n……共 " + lines.Count + " 项变更" : "") + "\r\n将写入 " + plan.Count + " 个文件：" + String.Join("、", plan.Select(f => System.IO.Path.GetFileName(f.Path))) + "\r\n保存会先备份；不会改 XLSX、不会重启服务。", "保存预览");
        }
        void Save()
        {
            Commit();
            string backup = model.Save(true);
            current = null; positions.Clear(); posGrid.DataSource = null;
            RefreshEntries(); Status();
            MessageBox.Show(this, backup.Length == 0 ? "没有需要保存的变化。" : "已保存。备份：\r\n" + backup + "\r\n请启动/重启服务端并在游戏内确认刷新位置。", "保存结果");
        }

        const string Help = "1. 在服务端根目录运行会自动加载 spawn_npc.lua，也可手动选择目录。\r\n2. 左侧选择刷新条目；右侧可改启用状态、NPC 模板ID、数量、时间和多个坐标点。\r\n3. 时间填 '0' 表示常驻；否则格式为 '2020-05-18 20:15:00 86400 3650'（起始时间 间隔秒 重复次数）。\r\n4. 坐标中 scene 为地图ID，可用「从地图列表选择」按中文名挑选；x/y/z 按游戏内坐标填写，range 为随机半径。\r\n5. 支持新增、复制、删除条目。脚本里的 --[[ ... ]] 注释块和未修改的条目原样保留。\r\n6. 保存前请停服；工具检查进程但不会自动停服。只写 spawn_npc.lua，不动 XLSX 和客户端。\r\n7. 备份在 SpawnEditorBackups，写入失败会尝试回滚；云端部署需同步 LUA 后完整重启。\r\n8. 回滚：停服，把备份目录里的 spawn_npc.lua 复制回 commonconfig/script/activity，再启动。\r\n9. 常规怪物刷新点疑固化在地图二进制资源中，本工具只编辑 spawn_npc.lua 中可文本配置的条目。\r\n";
    }

    public class NpcPicker : Form
    {
        public int SelectedId { get; set; }
        readonly Model model; readonly TextBox search = new TextBox { Dock = DockStyle.Top };
        readonly DataGridView list = new DataGridView { Dock = DockStyle.Fill, ReadOnly = true, AllowUserToAddRows = false, RowHeadersVisible = false, SelectionMode = DataGridViewSelectionMode.FullRowSelect, MultiSelect = false, AutoSizeColumnsMode = DataGridViewAutoSizeColumnsMode.Fill };
        public NpcPicker(Model m)
        {
            model = m; Text = "选择 NPC 模板（双击选择）"; Size = new Size(650, 600); StartPosition = FormStartPosition.CenterParent; Font = new Font("Microsoft YaHei UI", 10);
            Controls.Add(list); Controls.Add(search);
            search.TextChanged += (s, e) => RefreshList();
            list.CellDoubleClick += (s, e) => Apply();
            RefreshList();
        }
        void RefreshList()
        {
            string q = search.Text.Trim();
            list.DataSource = model.ValidTemplates.Where(id => q.Length == 0 || (id + " " + model.NameOf(id)).IndexOf(q, StringComparison.OrdinalIgnoreCase) >= 0)
                .OrderBy(id => id).Take(1000).Select(id => new { ID = id, 名称 = model.NameOf(id) }).ToList();
        }
        void Apply() { if (list.CurrentRow == null) { MessageBox.Show(this, "请先选择一行。"); return; } SelectedId = Convert.ToInt32(list.CurrentRow.Cells[0].Value); DialogResult = DialogResult.OK; }
    }

    public class ScenePicker : Form
    {
        public int SelectedId { get; set; }
        readonly Model model; readonly TextBox search = new TextBox { Dock = DockStyle.Top };
        readonly DataGridView list = new DataGridView { Dock = DockStyle.Fill, ReadOnly = true, AllowUserToAddRows = false, RowHeadersVisible = false, SelectionMode = DataGridViewSelectionMode.FullRowSelect, MultiSelect = false, AutoSizeColumnsMode = DataGridViewAutoSizeColumnsMode.Fill };
        public ScenePicker(Model m)
        {
            model = m; Text = "选择地图（双击选择）"; Size = new Size(650, 600); StartPosition = FormStartPosition.CenterParent; Font = new Font("Microsoft YaHei UI", 10);
            Controls.Add(list); Controls.Add(search);
            search.TextChanged += (s, e) => RefreshList();
            list.CellDoubleClick += (s, e) => Apply();
            RefreshList();
        }
        void RefreshList()
        {
            string q = search.Text.Trim();
            list.DataSource = model.Scenes.Values.Where(s => q.Length == 0 || (s.ID + " " + s.Name + " " + s.Export).IndexOf(q, StringComparison.OrdinalIgnoreCase) >= 0)
                .OrderBy(s => s.ID).Select(s => new { ID = s.ID, 地图名 = s.Name, 资源名 = s.Export }).ToList();
        }
        void Apply() { if (list.CurrentRow == null) { MessageBox.Show(this, "请先选择一行。"); return; } SelectedId = Convert.ToInt32(list.CurrentRow.Cells[0].Value); DialogResult = DialogResult.OK; }
    }

    static class Program
    {
        [STAThread]
        static int Main(string[] args)
        {
            if (args.Length > 0 && args[0] == "--self-test") return Tests.Run();
            if (args.Length == 2 && args[0] == "--probe")
            {
                string result;
                try
                {
                    var m = new Model(); m.Load(args[1]);
                    result = "OK\r\n刷新条目=" + m.ActiveCount + "\r\nNPC模板=" + m.ValidTemplates.Count + "\r\n地图=" + m.Scenes.Count + "\r\n根目录=" + m.Root;
                }
                catch (Exception ex) { result = "FAIL\r\n" + ex.Message; }
                try { File.WriteAllText(Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "probe-result.txt"), result, Files.Utf8); } catch { }
                return 0;
            }
            Application.SetUnhandledExceptionMode(UnhandledExceptionMode.CatchException);
            Application.ThreadException += (s, e) =>
            {
                string p = Path.Combine(Path.GetTempPath(), "CQYH-spawn-editor-error.log");
                try { File.AppendAllText(p, DateTime.Now.ToString("o") + "\r\n" + e.Exception + "\r\n", Files.Utf8); } catch { }
                MessageBox.Show("界面操作未完成：" + e.Exception.Message + "\r\n未自动保存。错误日志：" + p, "刷新位置编辑器", MessageBoxButtons.OK, MessageBoxIcon.Warning);
            };
            try
            {
                Application.EnableVisualStyles(); Application.SetCompatibleTextRenderingDefault(false);
                var form = new EditorForm();
                Application.Run(form);
                return 0;
            }
            catch (Exception ex)
            {
                string p = Path.Combine(Path.GetTempPath(), "CQYH-spawn-editor-startup.log");
                try { File.WriteAllText(p, DateTime.Now.ToString("o") + "\r\n" + ex, Files.Utf8); } catch { }
                try { MessageBox.Show("启动失败：" + ex.Message + "\r\n日志：" + p, "刷新位置编辑器", MessageBoxButtons.OK, MessageBoxIcon.Error); } catch { }
                return 1;
            }
        }
    }
}

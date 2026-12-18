#nullable disable
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

namespace MonsterDrops
{
    public class SourceDropRow : INotifyPropertyChanged
    {
        int group, denom = 1, min = 1, max = 1;
        string item = "", note = "";
        public int Group { get { return group; } set { group = value; Raise("Group"); } }
        public int Denom { get { return denom; } set { denom = value; Raise("Denom"); } }
        public string Item { get { return item; } set { item = value ?? ""; Raise("Item"); } }
        public int Min { get { return min; } set { min = value; Raise("Min"); } }
        public int Max { get { return max; } set { max = value; Raise("Max"); } }
        public string Note { get { return note; } set { note = value ?? ""; Raise("Note"); } }
        public event PropertyChangedEventHandler PropertyChanged;
        void Raise(string name) { var h = PropertyChanged; if (h != null) h(this, new PropertyChangedEventArgs(name)); }
    }

    public class SourceMonsterView : INotifyPropertyChanged
    {
        public int TargetId { get; set; }
        public int JsonId { get; set; }
        public int FileId { get; set; }
        public string Name { get; set; }
        public string WsName { get; set; }
        public string Status { get; set; }
        public string CallText { get; set; }
        public int Lines { get; set; }
        public string Reason { get; set; }
        internal SourceFile File;
        public event PropertyChangedEventHandler PropertyChanged;
        internal void RefreshCount()
        {
            Lines = File == null ? 0 : File.Rows.Count;
            var h = PropertyChanged;
            if (h != null) h(this, new PropertyChangedEventArgs("Lines"));
        }
    }

    class SourceFile
    {
        public string Key, Path, EncodingName = "utf-8";
        public readonly List<SourceDropRow> Rows = new List<SourceDropRow>();
        public readonly List<string> Calls = new List<string>();
        public readonly List<string> Comments = new List<string>();
    }

    class SourceRecord
    {
        public string Name;
        public int JsonId;
        public int FileId;
    }

    class PlannedSlot
    {
        public int Chance;
        public string Label;
        public readonly List<PlannedItem> Items = new List<PlannedItem>();
    }

    class PlannedItem
    {
        public int ItemId, Weight, Min, Max;
        public string Source;
    }

    public class SourceSyncEngine
    {
        public string DropFolder, DataRoot, ServerRoot;
        public int RateDivisor = 3;
        public readonly List<SourceMonsterView> Monsters = new List<SourceMonsterView>();
        readonly Dictionary<string, SourceFile> files = new Dictionary<string, SourceFile>(StringComparer.OrdinalIgnoreCase);
        readonly Dictionary<string, SourceRecord> records = new Dictionary<string, SourceRecord>(StringComparer.OrdinalIgnoreCase);
        readonly Dictionary<string, List<int>> sourceItems = new Dictionary<string, List<int>>(StringComparer.Ordinal);
        readonly Dictionary<int, string> wsItems = new Dictionary<int, string>();
        readonly Dictionary<string, List<int>> wsItemNames = new Dictionary<string, List<int>>(StringComparer.Ordinal);
        readonly Dictionary<int, string> wsNpcs = new Dictionary<int, string>();
        readonly Dictionary<string, List<int>> wsNpcNames = new Dictionary<string, List<int>>(StringComparer.Ordinal);
        static readonly Regex NameRe = new Regex("\"怪物名字\"\\s*:\\s*\"([^\"\\\\]*)\"");
        static readonly Regex IdRe = new Regex("\"怪物编号\"\\s*:\\s*(\\d+)");
        static readonly Regex ItemNameRe = new Regex("\"物品名字\"\\s*:\\s*\"([^\"\\\\]*)\"");
        static readonly Regex ItemIdRe = new Regex("\"物品编号\"\\s*:\\s*(\\d+)");
        const int GroupBase = 1000000050;

        public static string InferDataRoot(string dropFolder)
        {
            var drop = new DirectoryInfo(dropFolder);
            var npc = drop.Parent;
            if (npc == null) return "";
            if (string.Equals(npc.Name, "Npc数据", StringComparison.OrdinalIgnoreCase) && npc.Parent != null) return npc.Parent.FullName;
            if (npc.Parent != null && string.Equals(npc.Parent.Name, "Npc数据", StringComparison.OrdinalIgnoreCase) && npc.Parent.Parent != null) return npc.Parent.Parent.FullName;
            return "";
        }

        public void Load(string dropFolder, string dataRoot, string serverRoot)
        {
            if (!Directory.Exists(dropFolder)) throw new Exception("爆率文件夹不存在。");
            DropFolder = dropFolder;
            DataRoot = string.IsNullOrEmpty(dataRoot) ? InferDataRoot(dropFolder) : dataRoot;
            ServerRoot = serverRoot;
            if (string.IsNullOrEmpty(DataRoot) || !Directory.Exists(Path.Combine(DataRoot, "Npc数据", "怪物数据"))) throw new Exception("找不到源服怪物数据。请指定数据根目录（含 Npc数据 和 物品数据 的 System 目录）。");
            if (!Directory.Exists(Path.Combine(DataRoot, "物品数据"))) throw new Exception("数据根目录下没有“物品数据”。");
            string setting = Path.Combine(serverRoot, "commonconfig", "setting");
            if (!File.Exists(Path.Combine(setting, "drop_npc_id.txt"))) throw new Exception("目标服务端里没有 commonconfig\\setting\\drop_npc_id.txt。");
            files.Clear(); records.Clear(); sourceItems.Clear(); wsItems.Clear(); wsItemNames.Clear(); wsNpcs.Clear(); wsNpcNames.Clear(); Monsters.Clear();
            LoadSourceItems(Path.Combine(DataRoot, "物品数据"));
            LoadRecords(Path.Combine(DataRoot, "Npc数据", "怪物数据"));
            LoadWs(setting);
            foreach (var path in Directory.GetFiles(dropFolder, "*.txt", SearchOption.AllDirectories).OrderBy(p => p, StringComparer.OrdinalIgnoreCase))
            {
                var file = ParseFile(path);
                if (files.ContainsKey(file.Key)) continue;
                files[file.Key] = file;
            }
            var jsonCounts = new Dictionary<int, int>();
            var fileCounts = new Dictionary<int, int>();
            foreach (var rec in records.Values)
            {
                jsonCounts[rec.JsonId] = jsonCounts.ContainsKey(rec.JsonId) ? jsonCounts[rec.JsonId] + 1 : 1;
                if (rec.FileId > 0) fileCounts[rec.FileId] = fileCounts.ContainsKey(rec.FileId) ? fileCounts[rec.FileId] + 1 : 1;
            }
            var used = new HashSet<int>();
            var chosen = new List<SourceMonsterView>();
            foreach (var rec in records.Values)
            {
                int id; string reason;
                Choose(rec, jsonCounts, fileCounts, out id, out reason);
                SourceFile file;
                files.TryGetValue(rec.Name, out file);
                if (file == null && reason != "unique-id" && reason != "id-and-name" && reason != "display-name") continue;
                var view = new SourceMonsterView { Name = rec.Name, JsonId = rec.JsonId, FileId = rec.FileId, TargetId = id, Reason = reason, WsName = id > 0 && wsNpcs.ContainsKey(id) ? wsNpcs[id] : "", File = file, CallText = file == null ? "" : string.Join("、", file.Calls.ToArray()) };
                view.Status = StatusOf(view);
                view.RefreshCount();
                chosen.Add(view);
            }
            chosen.Sort((a, b) =>
            {
                int ra = Rank(a.Reason), rb = Rank(b.Reason);
                if (ra != rb) return ra - rb;
                return a.TargetId - b.TargetId;
            });
            foreach (var view in chosen)
            {
                if (view.TargetId > 0 && !used.Add(view.TargetId) && view.Status == "可同步") view.Status = "编号已被占用";
                if (view.File != null || view.Status == "可同步") Monsters.Add(view);
            }
            foreach (var file in files.Values)
            {
                if (records.ContainsKey(file.Key)) continue;
                var view = new SourceMonsterView { Name = file.Key, Status = "通用文件", Reason = "template", File = file, CallText = string.Join("、", file.Calls.ToArray()), WsName = "只编辑TXT，不同步成怪物" };
                view.RefreshCount();
                Monsters.Add(view);
            }
            Monsters.Sort((a, b) =>
            {
                int c = string.Compare(a.Status, b.Status, StringComparison.Ordinal);
                if (c != 0) return a.Status == "可同步" ? -1 : b.Status == "可同步" ? 1 : c;
                return a.TargetId != b.TargetId ? a.TargetId - b.TargetId : string.Compare(a.Name, b.Name, StringComparison.Ordinal);
            });
            RefreshNotes();
        }

        static int Rank(string reason) { return reason == "unique-id" || reason == "id-and-name" ? 0 : reason == "display-name" ? 1 : 2; }

        static string StatusOf(SourceMonsterView view)
        {
            if (view.File == null) return "无爆率文件";
            if (view.Reason == "chinese-name-conflict") return "名称冲突";
            if (view.Reason == "ambiguous-id") return "编号冲突";
            if (view.TargetId <= 0) return "无对应模板";
            return "可同步";
        }

        public void RefreshNotes()
        {
            foreach (var view in Monsters) if (view.File != null) foreach (var row in view.File.Rows) row.Note = NoteFor(row);
        }

        public void RefreshRow(SourceDropRow row) { if (row != null) row.Note = NoteFor(row); }

        string NoteFor(SourceDropRow row)
        {
            if (row.Denom <= 0) return "几率分母无效";
            if (string.IsNullOrEmpty((row.Item ?? "").Trim())) return "没有物品名";
            string how; int id = ResolveItem(row.Item.Trim(), out how);
            if (id < 0) return how == "unknown" ? "源服没有这个物品" : "当前服没有这个物品";
            int chance = ChanceOf(1.0 / (row.Denom * Math.Max(1, RateDivisor)));
            return (how == "money" ? "金币" : "物品 " + id) + "  约 " + chance + "/1000000";
        }

        public SourceMonsterView Find(string text)
        {
            text = (text ?? "").Trim();
            if (text.Length == 0) return null;
            int id;
            if (int.TryParse(text, NumberStyles.Integer, CultureInfo.InvariantCulture, out id))
            {
                SourceMonsterView exact = null;
                foreach (var view in Monsters)
                {
                    if (view.Status != "可同步") continue;
                    if (view.TargetId == id || view.JsonId == id || view.FileId == id) { exact = view; break; }
                }
                if (exact != null) return exact;
            }
            foreach (var view in Monsters) if (string.Equals(view.Name, text, StringComparison.OrdinalIgnoreCase) && view.File != null) return view;
            return null;
        }

        public List<SourceMonsterView> Search(string text)
        {
            text = (text ?? "").Trim();
            if (text.Length == 0) return Monsters.ToList();
            int id;
            bool numeric = int.TryParse(text, NumberStyles.Integer, CultureInfo.InvariantCulture, out id);
            return Monsters.Where(view => (numeric && (view.TargetId == id || view.JsonId == id || view.FileId == id)) || (view.Name != null && view.Name.IndexOf(text, StringComparison.OrdinalIgnoreCase) >= 0) || (view.WsName != null && view.WsName.IndexOf(text, StringComparison.OrdinalIgnoreCase) >= 0)).ToList();
        }

        public void SaveFile(SourceMonsterView view)
        {
            if (view == null || view.File == null) throw new Exception("这只怪物没有可写的爆率 TXT。");
            var file = view.File;
            var sb = new StringBuilder();
            foreach (var comment in file.Comments) sb.Append(comment).Append("\r\n");
            foreach (var call in file.Calls) sb.Append("#CALL ").Append(call).Append(".txt\r\n");
            int open = 0;
            foreach (var row in file.Rows)
            {
                int group = row.Group < 0 ? 0 : row.Group;
                if (group == 0)
                {
                    if (open != 0) { sb.Append("#END\r\n"); open = 0; }
                }
                else if (group != open)
                {
                    if (open != 0) sb.Append("#END\r\n");
                    sb.Append("#BEGIN\r\n");
                    open = group;
                }
                int denom = row.Denom < 1 ? 1 : row.Denom;
                int min = row.Min < 1 ? 1 : row.Min;
                int max = row.Max < min ? min : row.Max;
                sb.Append("1/").Append(denom).Append(" ").Append((row.Item ?? "").Trim());
                if (max != 1 || min != 1) sb.Append(" ").Append(max).Append(" ").Append(min);
                sb.Append("\r\n");
            }
            if (open != 0) sb.Append("#END\r\n");
            var encoding = file.EncodingName == "gbk" ? Encoding.GetEncoding(936) : new UTF8Encoding(false);
            File.WriteAllText(file.Path, sb.ToString(), encoding);
            view.RefreshCount();
        }

        public string Apply(IList<SourceMonsterView> selected)
        {
            if (RateDivisor < 1) throw new Exception("降低倍数至少为 1。");
            var targets = (selected ?? Monsters).Where(view => view.Status == "可同步" && view.File != null).ToList();
            if (targets.Count == 0) throw new Exception("没有可同步的怪物。");
            string setting = Path.Combine(ServerRoot, "commonconfig", "setting");
            var drops = Table.Load(Path.Combine(setting, "drop_npc_id.txt"));
            var groups = Table.Load(Path.Combine(setting, "drop_group.txt"));
            int maxGroup = 0;
            foreach (var row in groups.Rows)
            {
                int gid; if (int.TryParse(groups.Get(row, "DropGroupID").Trim(), out gid) && gid > maxGroup) maxGroup = gid;
            }
            int next = Math.Max(maxGroup + 1, GroupBase);
            var keyToId = new Dictionary<string, int>();
            var newRows = new List<string[]>();
            string[] template = groups.Rows.Count > 0 ? groups.Pad(groups.Rows[0]) : new string[groups.Header.Length];
            var plans = new Dictionary<int, List<SlotHold>>();
            var skipped = new Dictionary<string, int>();
            int slotTrim = 0, groupTrim = 0;
            foreach (var view in targets)
            {
                var entries = Effective(view.File, 0);
                var slots = BuildSlots(entries, skipped, ref groupTrim);
                if (slots.Count > 128) { slotTrim += slots.Count - 128; slots = slots.GetRange(0, 128); }
                if (slots.Count == 0) continue;
                foreach (var slot in slots)
                {
                    var key = string.Join("|", slot.Items.Select(item => item.ItemId + ":" + item.Weight + ":" + item.Min + ":" + item.Max).ToArray());
                    int gid;
                    if (!keyToId.TryGetValue(key, out gid))
                    {
                        gid = next++;
                        keyToId[key] = gid;
                        foreach (var item in slot.Items)
                        {
                            var row = (string[])template.Clone();
                            for (int i = 0; i < groups.Header.Length; i++) if (groups.Header[i] != "desc") row[i] = "0";
                            groups.Set(row, "DropGroupID", gid.ToString(CultureInfo.InvariantCulture));
                            groups.Set(row, "Enabled", "1");
                            groups.Set(row, "ModChanceByLevel", "1");
                            groups.Set(row, "RandomDur", "0");
                            groups.Set(row, "Item", item.ItemId.ToString(CultureInfo.InvariantCulture));
                            groups.Set(row, "Weight", item.Weight.ToString(CultureInfo.InvariantCulture));
                            groups.Set(row, "CountMin", item.Min.ToString(CultureInfo.InvariantCulture));
                            groups.Set(row, "CountMax", item.Max.ToString(CultureInfo.InvariantCulture));
                            if (groups.ColOpt("desc") >= 0) groups.Set(row, "desc", Clean(item.Source));
                            newRows.Add(groups.Pad(row));
                        }
                    }
                    List<SlotHold> held;
                    if (!plans.TryGetValue(view.TargetId, out held)) plans[view.TargetId] = held = new List<SlotHold>();
                    held.Add(new SlotHold { Chance = slot.Chance, Label = slot.Label, GroupId = gid });
                }
            }
            if (plans.Count == 0) throw new Exception("这些怪物的物品在当前服都不存在，没有写入。");
            var rows = drops.Rows.Select(row => (string[])row.Clone()).ToList();
            var index = new Dictionary<int, int>();
            for (int i = 0; i < rows.Count; i++)
            {
                int id; if (int.TryParse(drops.Get(rows[i], "NpcTemplateID").Trim(), out id) && !index.ContainsKey(id)) index[id] = i;
            }
            int changed = 0, added = 0;
            foreach (var pair in plans)
            {
                string[] row;
                if (index.ContainsKey(pair.Key)) { row = drops.Pad(rows[index[pair.Key]]); rows[index[pair.Key]] = row; changed++; }
                else
                {
                    row = new string[drops.Header.Length];
                    for (int i = 0; i < row.Length; i++) row[i] = "0";
                    drops.Set(row, "NpcTemplateID", pair.Key.ToString(CultureInfo.InvariantCulture));
                    if (drops.ColOpt("npcname") >= 0) drops.Set(row, "npcname", wsNpcs.ContainsKey(pair.Key) ? wsNpcs[pair.Key] : "");
                    if (drops.ColOpt("npcmap") >= 0) drops.Set(row, "npcmap", "");
                    rows.Add(row); added++;
                }
                var used = new HashSet<int>();
                for (int n = 0; n < pair.Value.Count; n++)
                {
                    var slot = pair.Value[n];
                    used.Add(n + 1);
                    drops.Set(row, "DropGroupID" + (n + 1), slot.GroupId.ToString(CultureInfo.InvariantCulture));
                    drops.Set(row, "DropChance" + (n + 1), slot.Chance.ToString(CultureInfo.InvariantCulture));
                    if (drops.ColOpt("GroupName" + (n + 1)) >= 0) drops.Set(row, "GroupName" + (n + 1), Clean(slot.Label));
                }
                for (int n = 1; n <= 128; n++)
                {
                    if (used.Contains(n)) continue;
                    int oldG, oldC;
                    int.TryParse(drops.Get(row, "DropGroupID" + n).Trim(), out oldG);
                    int.TryParse(drops.Get(row, "DropChance" + n).Trim(), out oldC);
                    if (oldG > 0 || oldC > 0)
                    {
                        drops.Set(row, "DropGroupID" + n, "0");
                        drops.Set(row, "DropChance" + n, "0");
                        if (drops.ColOpt("GroupName" + n) >= 0) drops.Set(row, "GroupName" + n, "0");
                    }
                }
            }
            string stamp = DateTime.Now.ToString("yyyyMMdd-HHmmss");
            string backup = Path.Combine(ServerRoot, "DropEditorBackups", "源服爆率同步-" + stamp);
            Directory.CreateDirectory(backup);
            File.Copy(Path.Combine(setting, "drop_npc_id.txt"), Path.Combine(backup, "drop_npc_id.txt"), true);
            File.Copy(Path.Combine(setting, "drop_group.txt"), Path.Combine(backup, "drop_group.txt"), true);
            try
            {
                Files.Atomic(Path.Combine(setting, "drop_group.txt"), groups.Bytes(groups.Rows.Select(row => groups.Pad(row)).Concat(newRows)));
                Files.Atomic(Path.Combine(setting, "drop_npc_id.txt"), drops.Bytes(rows.Select(row => drops.Pad(row))));
            }
            catch
            {
                File.Copy(Path.Combine(backup, "drop_npc_id.txt"), Path.Combine(setting, "drop_npc_id.txt"), true);
                File.Copy(Path.Combine(backup, "drop_group.txt"), Path.Combine(setting, "drop_group.txt"), true);
                throw;
            }
            var skipText = string.Join("、", skipped.OrderByDescending(p => p.Value).Take(8).Select(p => p.Key).ToArray());
            return "已同步 " + plans.Count + " 只怪物（更新 " + changed + " 行，新增 " + added + " 行），新建掉落组 " + keyToId.Count + " 个。几率已降低 " + RateDivisor + " 倍。\r\n备份：" + backup + (skipText.Length > 0 ? "\r\n未写入的物品：" + skipText : "") + (groupTrim + slotTrim > 0 ? "\r\n超出 64 件的组或 128 个槽已截断。" : "") + "\r\n游戏服需要重启后才会读到新爆率。重复同步留下的旧组，可在“未引用的掉落组”里删除。";
        }

        List<SourceDropRow> Effective(SourceFile file, int depth)
        {
            var rows = new List<SourceDropRow>();
            if (file == null || depth > 3) return rows;
            rows.AddRange(file.Rows);
            if (file.Calls.Count == 0) return rows;
            SourceFile called;
            if (files.TryGetValue(file.Calls[0], out called)) rows.AddRange(Effective(called, depth + 1));
            return rows;
        }

        List<PlannedSlot> BuildSlots(List<SourceDropRow> rows, Dictionary<string, int> skipped, ref int groupTrim)
        {
            var result = new List<PlannedSlot>();
            for (int i = 0; i < rows.Count;)
            {
                int group = rows[i].Group;
                var batch = new List<SourceDropRow>();
                if (group <= 0) { batch.Add(rows[i]); i++; }
                else
                {
                    while (i < rows.Count && rows[i].Group == group) { batch.Add(rows[i]); i++; }
                }
                var ready = new List<PlannedItem>();
                var probs = new List<double>();
                foreach (var row in batch)
                {
                    string how; int itemId = ResolveItem((row.Item ?? "").Trim(), out how);
                    if (itemId < 0 || row.Denom <= 0)
                    {
                        string name = (row.Item ?? "").Trim();
                        if (name.Length > 0) skipped[name] = skipped.ContainsKey(name) ? skipped[name] + 1 : 1;
                        continue;
                    }
                    int min = row.Min < 1 ? 1 : row.Min, max = row.Max < min ? min : row.Max;
                    ready.Add(new PlannedItem { ItemId = itemId, Min = min, Max = max, Source = row.Item.Trim() });
                    probs.Add(1.0 / (row.Denom * RateDivisor));
                }
                if (ready.Count == 0) continue;
                if (ready.Count > 64) { groupTrim += ready.Count - 64; ready = ready.GetRange(0, 64); probs = probs.GetRange(0, 64); }
                var shares = Marginals(probs.ToArray());
                double total = 0; foreach (var share in shares) total += share;
                int chance = ChanceOf(total);
                if (chance <= 0) continue;
                for (int n = 0; n < ready.Count; n++)
                {
                    int weight = ready.Count == 1 ? 1 : (int)(shares[n] * 1000000 + 0.5);
                    if (weight < 1 && shares[n] > 0) weight = 1;
                    ready[n].Weight = weight;
                }
                if (ready.Sum(item => item.Weight) <= 0) continue;
                var slot = new PlannedSlot { Chance = chance, Label = ready.Count == 1 ? ready[0].Source : "分组" + group + ":" + string.Join("/", ready.Take(3).Select(item => item.Source).ToArray()) };
                slot.Items.AddRange(ready);
                result.Add(slot);
            }
            return result;
        }

        int ResolveItem(string name, out string how)
        {
            how = "missing";
            if (name.Length == 0) { how = "unknown"; return -1; }
            List<int> ids;
            int sourceId = -1;
            if (sourceItems.TryGetValue(name, out ids) && ids.Count > 0) sourceId = ids[0];
            if (sourceId == 0 || sourceId == 1 || name == "金币" || name == "银币")
            {
                how = "money";
                return sourceId == 0 || name == "银币" ? 0 : 1;
            }
            if (sourceId >= 20 && wsItems.ContainsKey(sourceId)) { how = "id"; return sourceId; }
            List<int> named;
            if (wsItemNames.TryGetValue(name, out named) && named.Count == 1 && named[0] >= 20) { how = "name"; return named[0]; }
            how = sourceId < 0 && (ids == null || ids.Count == 0) ? "unknown" : "missing";
            return -1;
        }

        void Choose(SourceRecord rec, Dictionary<int, int> jsonCounts, Dictionary<int, int> fileCounts, out int id, out string reason)
        {
            id = 0; reason = "no-unique-id";
            var options = new List<int>();
            if (jsonCounts[rec.JsonId] == 1) options.Add(rec.JsonId);
            if (rec.FileId > 0 && fileCounts.ContainsKey(rec.FileId) && fileCounts[rec.FileId] == 1 && !options.Contains(rec.FileId)) options.Add(rec.FileId);
            if (options.Count == 1 && wsNpcs.ContainsKey(options[0]))
            {
                id = options[0];
                reason = NamesCompatible(rec.Name, wsNpcs[id], id) ? "unique-id" : "chinese-name-conflict";
                if (reason != "unique-id") id = 0;
                return;
            }
            if (options.Count > 1)
            {
                foreach (var option in options) if (wsNpcs.ContainsKey(option) && wsNpcs[option] == rec.Name) { id = option; reason = "id-and-name"; return; }
                reason = "ambiguous-id";
                return;
            }
            List<int> hits;
            if (wsNpcNames.TryGetValue(rec.Name, out hits) && hits.Count == 1) { id = hits[0]; reason = "display-name"; }
        }

        static bool HasCjk(string text) { foreach (var ch in text) if (ch >= 0x4e00 && ch <= 0x9fff) return true; return false; }
        static void Stem(string text, out string stem, out string suffix)
        {
            text = (text ?? "").Trim(); int end = text.Length;
            while (end > 0 && char.IsDigit(text[end - 1])) end--;
            stem = text.Substring(0, end).Trim(); suffix = text.Substring(end);
        }
        static bool NamesCompatible(string source, string ws, int templateId)
        {
            source = (source ?? "").Trim(); ws = (ws ?? "").Trim();
            if (ws.Length == 0 || !HasCjk(ws) || source == ws) return true;
            string ss, su, wsStem, wu; Stem(source, out ss, out su); Stem(ws, out wsStem, out wu);
            if (ss.Length > 0 && ss == wsStem && (su == wu || su.Length == 0 || su == templateId.ToString(CultureInfo.InvariantCulture) || wu.Length == 0)) return true;
            if (su == templateId.ToString(CultureInfo.InvariantCulture) && ss.Length > 0 && wsStem.Length > 0 && (ss.IndexOf(wsStem, StringComparison.Ordinal) >= 0 || wsStem.IndexOf(ss, StringComparison.Ordinal) >= 0)) return true;
            if (ws.Length > 0 && source.StartsWith(ws, StringComparison.Ordinal)) return true;
            if (source.Length > 0 && ws.StartsWith(source, StringComparison.Ordinal)) return true;
            return false;
        }

        static double[] Marginals(double[] probs)
        {
            int n = probs.Length; var result = new double[n];
            if (n == 1) { result[0] = probs[0]; return result; }
            for (int i = 0; i < n; i++)
            {
                var e = new double[n]; e[0] = 1; int used = 0;
                for (int j = 0; j < n; j++)
                {
                    if (j == i) continue;
                    double q = 1 - probs[j]; used++;
                    for (int k = used; k >= 1; k--) e[k] += e[k - 1] * q;
                }
                double acc = 0, choose = 1;
                for (int k = 0; k < n; k++)
                {
                    if (k > 0) choose *= (double)(n - k) / k;
                    acc += e[k] / (n * choose);
                }
                result[i] = probs[i] * acc;
            }
            return result;
        }

        static int ChanceOf(double prob)
        {
            if (prob <= 0) return 0;
            int value = (int)(prob * 1000000 + 0.5);
            if (value < 1) return 1;
            return value > 1000000 ? 1000000 : value;
        }

        static string Clean(string text)
        {
            text = (text ?? "").Replace("\t", " ").Replace("\r", " ").Replace("\n", " ");
            return text.Length > 80 ? text.Substring(0, 80) : text;
        }

        SourceFile ParseFile(string path)
        {
            var raw = File.ReadAllBytes(path);
            string text; string encoding = "utf-8";
            if (raw.Length > 2 && raw[0] == 255 && raw[1] == 254) text = Encoding.Unicode.GetString(raw, 2, raw.Length - 2);
            else { try { text = new UTF8Encoding(false, true).GetString(raw); } catch (DecoderFallbackException) { text = Encoding.GetEncoding(936).GetString(raw); encoding = "gbk"; } }
            var file = new SourceFile { Key = Path.GetFileNameWithoutExtension(path), Path = path, EncodingName = encoding };
            foreach (var rawLine in text.Split(new[] { "\r\n", "\n" }, StringSplitOptions.None))
            {
                var line = rawLine.Trim();
                if (line.Length == 0) continue;
                if (line.StartsWith(";")) { file.Comments.Add(line); continue; }
                var parts = line.Split(new[] { ' ', '\t' }, StringSplitOptions.RemoveEmptyEntries);
                if (line.StartsWith("#CALL") && parts.Length == 2)
                {
                    var call = parts[1];
                    if (call.EndsWith(".txt", StringComparison.OrdinalIgnoreCase)) call = call.Substring(0, call.Length - 4);
                    file.Calls.Add(call); continue;
                }
                if (line.StartsWith("#BEGIN") || line.StartsWith("#END")) { file.Rows.Add(new SourceDropRow { Item = line, Note = "标记" }); continue; }
                // 分组标记先按行收集，第二遍折叠。这里用临时 Note。
                file.Rows.Add(ParseLine(parts, line));
            }
            FoldGroups(file);
            return file;
        }

        static SourceDropRow ParseLine(string[] parts, string line)
        {
            if (parts.Length == 0) return new SourceDropRow { Item = line, Denom = 0 };
            var token = parts[0];
            if (token.StartsWith("#") && token.IndexOf('/') > 0) token = token.Substring(1);
            var prob = token.Split('/');
            int denom;
            if (prob.Length < 2 || !int.TryParse(prob[1], out denom) || denom <= 0 || parts.Length < 2) return new SourceDropRow { Item = line, Denom = 0, Note = "无法解析" };
            int max = 1, min = 1;
            if (parts.Length > 2) int.TryParse(parts[2], out max);
            if (parts.Length > 3) int.TryParse(parts[3], out min);
            if (min < 1) min = 1;
            if (max < min) { int swap = min; min = max; max = swap; if (min < 1) min = 1; }
            var name = parts[1];
            if (name.StartsWith("$") || name.StartsWith("#")) return new SourceDropRow { Item = name, Denom = denom, Note = "引用" };
            return new SourceDropRow { Item = name, Denom = denom, Min = min, Max = max };
        }

        static void FoldGroups(SourceFile file)
        {
            var folded = new List<SourceDropRow>();
            int current = 0, next = 0;
            foreach (var row in file.Rows)
            {
                if (row.Item == "#BEGIN") { next++; current = next; continue; }
                if (row.Item == "#END") { current = 0; continue; }
                if (row.Note == "引用")
                {
                    var call = row.Item.Substring(1);
                    file.Calls.Add(call);
                    continue;
                }
                row.Group = current;
                folded.Add(row);
            }
            file.Rows.Clear();
            file.Rows.AddRange(folded);
        }

        void LoadRecords(string root)
        {
            foreach (var path in Directory.GetFiles(root, "*.txt", SearchOption.AllDirectories))
            {
                if (string.Equals(Path.GetFileName(path), "_index.txt", StringComparison.OrdinalIgnoreCase)) continue;
                var bytes = File.ReadAllBytes(path); if (bytes.Length > 8192) Array.Resize(ref bytes, 8192);
                var text = Encoding.UTF8.GetString(bytes);
                var name = NameRe.Match(text); var id = IdRe.Match(text);
                if (!name.Success || !id.Success || records.ContainsKey(name.Groups[1].Value)) continue;
                int fileId; int.TryParse(Path.GetFileName(path).Split('-')[0], out fileId);
                records[name.Groups[1].Value] = new SourceRecord { Name = name.Groups[1].Value, JsonId = int.Parse(id.Groups[1].Value, CultureInfo.InvariantCulture), FileId = fileId };
            }
        }

        void LoadSourceItems(string root)
        {
            foreach (var path in Directory.GetFiles(root, "*.txt", SearchOption.AllDirectories))
            {
                var bytes = File.ReadAllBytes(path); if (bytes.Length > 4096) Array.Resize(ref bytes, 4096);
                var text = Encoding.UTF8.GetString(bytes);
                var name = ItemNameRe.Match(text); var id = ItemIdRe.Match(text);
                if (!name.Success || !id.Success) continue;
                List<int> list; if (!sourceItems.TryGetValue(name.Groups[1].Value, out list)) sourceItems[name.Groups[1].Value] = list = new List<int>();
                list.Add(int.Parse(id.Groups[1].Value, CultureInfo.InvariantCulture));
            }
        }

        void LoadWs(string setting)
        {
            foreach (var filename in new[] { "item.txt", "item_armor.txt" })
            {
                var path = Path.Combine(setting, filename); if (!File.Exists(path)) continue;
                var table = Table.Load(path);
                foreach (var row in table.Rows)
                {
                    int id; if (!int.TryParse(table.Get(row, "ID").Trim(), out id) || id <= 0 || wsItems.ContainsKey(id)) continue;
                    var name = table.Get(row, "Name").Trim();
                    wsItems[id] = name;
                    if (name.Length > 0)
                    {
                        List<int> list; if (!wsItemNames.TryGetValue(name, out list)) wsItemNames[name] = list = new List<int>();
                        list.Add(id);
                    }
                }
            }
            var npc = Table.Load(Path.Combine(setting, "npc.txt"));
            foreach (var row in npc.Rows)
            {
                int id; if (!int.TryParse(npc.Get(row, "TemplateID").Trim(), out id) || wsNpcs.ContainsKey(id)) continue;
                var name = npc.Get(row, "DisplayName").Trim();
                wsNpcs[id] = name;
                if (name.Length > 0)
                {
                    List<int> list; if (!wsNpcNames.TryGetValue(name, out list)) wsNpcNames[name] = list = new List<int>();
                    list.Add(id);
                }
            }
        }

        public static int SelfCheck()
        {
            var pair = Marginals(new[] { 0.5, 0.5 });
            var certain = Marginals(new[] { 1.0, 1.0 });
            if (Math.Abs(pair[0] - 0.375) > 1e-9 || Math.Abs(certain[0] + certain[1] - 1) > 1e-9) return Fail("分组概率");
            if (ChanceOf(1.0 / 900) != 1111 || ChanceOf(1.0 / 3) != 333333) return Fail("几率换算");
            if (!NamesCompatible("僵尸01", "僵尸01", 901) || !NamesCompatible("暗影刺客35", "Shadow Assassin 35", 1221)) return Fail("名称");
            if (NamesCompatible("祖玛弓箭手11", "祖玛弓箭手13", 9320)) return Fail("冲突名称被放过");
            if (!NamesCompatible("蜈蚣3401", "蜈蚣10", 3401)) return Fail("同编号改名");
            var file = ParseFileText(";\r\n#CALL 通用.txt\r\n#BEGIN\r\n1/10 裁决之杖\r\n#1/20 屠龙 2 1\r\n#END\r\n1/1 金币 100 50\r\n");
            if (file.Calls.Count != 1 || file.Calls[0] != "通用" || file.Rows.Count != 3 || file.Rows[0].Group == 0 || file.Rows[2].Group != 0 || file.Rows[1].Denom != 20 || file.Rows[1].Max != 2) return Fail("TXT解析");
            return 0;
        }

        static SourceFile ParseFileText(string text)
        {
            var path = Path.Combine(Path.GetTempPath(), "drop-sync-selfcheck.txt");
            File.WriteAllText(path, text, new UTF8Encoding(false));
            var engine = new SourceSyncEngine();
            return engine.ParseFile(path);
        }

        static int Fail(string message) { try { File.WriteAllText(Path.Combine(Path.GetTempPath(), "drop-sync-selfcheck-error.txt"), message, Encoding.UTF8); } catch { } return 1; }

        public static int RunBatch(string[] args)
        {
            string resultPath = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "sync-batch-result.txt");
            try
            {
                if (args.Length < 3) throw new Exception("用法：怪物掉落编辑器.exe --sync-batch 爆率文件夹 服务端根目录 [怪物ID或名字] [降低倍数]");
                var engine = new SourceSyncEngine();
                int rate = 3;
                if (args.Length >= 5) int.TryParse(args[4], out rate);
                if (rate < 1) rate = 3;
                engine.RateDivisor = rate;
                engine.Load(args[1], "", args[2]);
                IList<SourceMonsterView> selected = null;
                if (args.Length >= 4 && args[3].Length > 0 && args[3] != "*")
                {
                    var one = engine.Find(args[3]);
                    if (one == null || one.Status != "可同步") throw new Exception("没有找到可同步的怪物：" + args[3]);
                    selected = new List<SourceMonsterView> { one };
                }
                var text = engine.Apply(selected);
                File.WriteAllText(resultPath, text, Encoding.UTF8);
                return 0;
            }
            catch (Exception ex)
            {
                try { File.WriteAllText(resultPath, ex.Message, Encoding.UTF8); } catch { }
                return 1;
            }
        }
    }

    class SlotHold
    {
        public int Chance, GroupId;
        public string Label;
    }
}

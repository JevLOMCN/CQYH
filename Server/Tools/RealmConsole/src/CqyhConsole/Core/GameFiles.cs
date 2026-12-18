using System.Diagnostics;
using System.Text;

namespace CqyhConsole.Core;

public sealed record DropHit(int TemplateId, string Name, string Preview);
public sealed record ShopRow(int Id, string Name, int Count, string Slot, int Price, int Origin, string Raw);

public static class GameFiles
{
    static Encoding Utf16 => Encoding.Unicode;

    public static string DropNpcPath(ConsoleSettings s) => Path.Combine(s.SettingDir, "drop_npc_id.txt");
    public static string DropGroupPath(ConsoleSettings s) => Path.Combine(s.SettingDir, "drop_group.txt");
    public static string NpcPath(ConsoleSettings s) => Path.Combine(s.SettingDir, "npc.txt");
    public static string ShopPath(ConsoleSettings s) => Path.Combine(s.SettingDir, "real_money_shop.txt");

    public static string? FindEditor(params string[] nameParts)
    {
        var root = @"D:\1.05";
        if (!Directory.Exists(root)) return null;
        foreach (var dir in Directory.GetDirectories(root))
        {
            if (!nameParts.All(p => Path.GetFileName(dir).Contains(p, StringComparison.OrdinalIgnoreCase)))
                continue;
            var exe = Directory.GetFiles(dir, "*.exe", SearchOption.AllDirectories)
                .FirstOrDefault(f => !f.Contains(@"\obj\", StringComparison.OrdinalIgnoreCase)
                                  && !f.Contains(@"\bin\Debug\", StringComparison.OrdinalIgnoreCase));
            // Prefer published/root exe
            var top = Directory.GetFiles(dir, "*.exe", SearchOption.TopDirectoryOnly).FirstOrDefault();
            if (top != null) return top;
            if (exe != null) return exe;
        }
        return null;
    }

    public static void OpenExplorer(string path)
    {
        if (File.Exists(path))
            Process.Start("explorer.exe", "/select,\"" + path + "\"");
        else if (Directory.Exists(path))
            Process.Start("explorer.exe", path);
        else
            throw new FileNotFoundException(path);
    }

    public static void Launch(string? exe, string arguments = "")
    {
        if (string.IsNullOrEmpty(exe) || !File.Exists(exe))
            throw new FileNotFoundException("找不到外部工具", exe);
        Process.Start(new ProcessStartInfo
        {
            FileName = exe,
            Arguments = arguments,
            UseShellExecute = true,
            WorkingDirectory = Path.GetDirectoryName(exe)!,
        });
    }

    public static List<DropHit> SearchDrops(ConsoleSettings settings, string query, int limit = 80)
    {
        var path = DropNpcPath(settings);
        var list = new List<DropHit>();
        if (!File.Exists(path) || string.IsNullOrWhiteSpace(query)) return list;
        var q = query.Trim();
        bool numeric = int.TryParse(q, out var idQuery);
        // File is typically UTF-16 LE for WS setting tables.
        foreach (var enc in new[] { Utf16, Encoding.UTF8 })
        {
            try
            {
                using var reader = new StreamReader(path, enc, detectEncodingFromByteOrderMarks: true);
                string? line;
                int lineNo = 0;
                while ((line = reader.ReadLine()) != null && list.Count < limit)
                {
                    lineNo++;
                    if (lineNo <= 2 || line.Length == 0 || line.StartsWith('#')) continue;
                    var cols = line.Split('\t');
                    if (cols.Length < 2) continue;
                    if (!int.TryParse(cols[0], out var tid)) continue;
                    var name = cols.Length > 1 ? cols[1] : "";
                    bool hit = numeric ? tid == idQuery : name.Contains(q, StringComparison.OrdinalIgnoreCase);
                    if (!hit) continue;
                    list.Add(new DropHit(tid, name, line.Length > 120 ? line[..120] + "…" : line));
                }
                if (list.Count > 0 || enc == Encoding.UTF8) break;
            }
            catch { /* try next encoding */ }
        }
        return list;
    }

    public static List<ShopRow> LoadShop(ConsoleSettings settings)
    {
        var path = ShopPath(settings);
        var list = new List<ShopRow>();
        if (!File.Exists(path)) return list;
        // real_money_shop.txt is UTF-8 tab table: ItemID ItemCount Page Flag CurrentPrice OriginalPrice ...
        var lines = File.ReadAllLines(path, new UTF8Encoding(false));
        foreach (var line in lines)
        {
            if (string.IsNullOrWhiteSpace(line) || line.StartsWith('#') || line.StartsWith("ItemID", StringComparison.OrdinalIgnoreCase)) continue;
            var cols = line.Split('\t');
            if (cols.Length < 6) continue;
            if (!int.TryParse(cols[0], out var id)) continue; // skips metadata row "Both/Server/..."
            int.TryParse(cols.ElementAtOrDefault(1) ?? "1", out var count);
            var page = cols.ElementAtOrDefault(2) ?? "";
            var flag = cols.ElementAtOrDefault(3) ?? "";
            int.TryParse(cols.ElementAtOrDefault(4) ?? "0", out var price);
            int.TryParse(cols.ElementAtOrDefault(5) ?? "0", out var origin);
            var slot = "Page " + page + " / Flag " + flag;
            list.Add(new ShopRow(id, "#" + id, count, slot, price, origin, line));
        }
        return list;
    }

    public static void SaveShopPrice(ConsoleSettings settings, int id, int newPrice)
    {
        var path = ShopPath(settings);
        if (!File.Exists(path)) throw new FileNotFoundException(path);
        Encoding enc = new UTF8Encoding(false);
        var lines = File.ReadAllLines(path, enc).ToList();
        bool changed = false;
        for (int i = 0; i < lines.Count; i++)
        {
            var cols = lines[i].Split('\t');
            if (cols.Length < 6) continue;
            if (!int.TryParse(cols[0], out var rowId) || rowId != id) continue;
            cols[4] = newPrice.ToString();
            lines[i] = string.Join('\t', cols);
            changed = true;
            break;
        }
        if (!changed) throw new InvalidOperationException("没找到物品 " + id);
        var backup = path + ".bak-" + DateTime.Now.ToString("yyyyMMdd-HHmmss");
        File.Copy(path, backup, overwrite: false);
        File.WriteAllLines(path, lines, enc);
    }

    public static void RemoveShopRow(ConsoleSettings settings, int id)
    {
        var path = ShopPath(settings);
        if (!File.Exists(path)) throw new FileNotFoundException(path);
        Encoding enc = new UTF8Encoding(false);
        var lines = File.ReadAllLines(path, enc).ToList();
        int before = lines.Count;
        lines = lines.Where(line =>
        {
            var cols = line.Split('\t');
            return !(cols.Length > 0 && int.TryParse(cols[0], out var rowId) && rowId == id);
        }).ToList();
        if (lines.Count == before) throw new InvalidOperationException("没找到物品 " + id);
        var backup = path + ".bak-" + DateTime.Now.ToString("yyyyMMdd-HHmmss");
        File.Copy(path, backup, overwrite: false);
        File.WriteAllLines(path, lines, enc);
    }
}

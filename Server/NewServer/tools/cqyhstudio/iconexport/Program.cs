using System;
using System.IO;
using System.Linq;
using System.Collections.Generic;
using System.Drawing.Imaging;
using System.Text;
using System.Text.RegularExpressions;
using UELib;
using UELib.Core.Classes;

// Usage: iconexport <clientExportRoot> <outDir> [settingDir]
if (args.Length < 2) { Console.WriteLine("usage: iconexport <clientExportRoot> <outDir> [settingDir]"); return 1; }
string root = args[0], outDir = args[1];
string settingDir = args.Length > 2 ? args[2] : Path.GetFullPath(Path.Combine(AppContext.BaseDirectory, "..", "..", "..", "..", "..", "..", "bin", "commonconfig", "setting"));
Encoding.RegisterProvider(CodePagesEncodingProvider.Instance);

// (1) collect names
var cols = new (string file, string[] cols)[] {
    ("item.txt", new[]{"DisplayIcon","DisplayLargeIcon"}),
    ("item_armor.txt", new[]{"DisplayIcon","DisplayLargeIcon"}),
    ("mount.txt", new[]{"Icon"}),
    ("wings.txt", new[]{"IconPath"}) };
var rx = new Regex(@"(?:Texture2D\s*'?\s*)?([A-Za-z0-9_]+)\.([A-Za-z0-9_]+)'?\s*$");
var names = new SortedSet<(string pkg, string obj)>();
foreach (var (file, cs) in cols)
{
    var path = Path.Combine(settingDir, file);
    if (!File.Exists(path)) { Console.WriteLine($"[warn] missing table {path}"); continue; }
    var bytes = File.ReadAllBytes(path);
    string text = bytes.Length > 1 && bytes[0] == 0xFF && bytes[1] == 0xFE ? Encoding.Unicode.GetString(bytes, 2, bytes.Length - 2)
                : bytes.Length > 2 && bytes[0] == 0xEF && bytes[1] == 0xBB ? Encoding.UTF8.GetString(bytes, 3, bytes.Length - 3)
                : Encoding.UTF8.GetString(bytes);
    var lines = text.Split('\n');
    var header = lines[0].TrimEnd('\r').Split('\t');
    var idx = cs.Select(c => Array.IndexOf(header, c)).Where(i => i >= 0).ToArray();
    if (idx.Length == 0) Console.WriteLine($"[warn] {file}: no icon columns found");
    foreach (var line in lines.Skip(1))
    {
        var f = line.TrimEnd('\r').Split('\t');
        foreach (var i in idx)
        {
            if (i >= f.Length) continue;
            var m = rx.Match(f[i].Trim().Trim('"'));
            if (m.Success) names.Add((m.Groups[1].Value, m.Groups[2].Value));
        }
    }
}
Console.WriteLine($"distinct icon names: {names.Count}, packages: {names.Select(n => n.pkg).Distinct().Count()}");

// (2) index upk
var index = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
foreach (var f in Directory.EnumerateFiles(root, "*.upk", SearchOption.AllDirectories))
    index.TryAdd(Path.GetFileNameWithoutExtension(f), f);
Console.WriteLine($"indexed upk files: {index.Count}");

// (3) export
int ok = 0; var fails = new List<string>(); var reasons = new Dictionary<string, int>();
void Fail(string pkg, string obj, string why) { fails.Add($"{pkg}.{obj}\t{why}"); reasons[why] = reasons.GetValueOrDefault(why) + 1; }
foreach (var grp in names.GroupBy(n => n.pkg))
{
    if (!index.TryGetValue(grp.Key, out var upk)) { foreach (var n in grp) Fail(n.pkg, n.obj, "package not found"); continue; }
    UnrealPackage pkg = null;
    try
    {
        pkg = UnrealLoader.LoadFullPackage(upk, FileAccess.Read);
        if (pkg == null) throw new Exception("load returned null");
    }
    catch (Exception e) { foreach (var n in grp) Fail(n.pkg, n.obj, "package load error: " + e.GetType().Name); continue; }
    foreach (var n in grp)
    {
        try
        {
            var tex = pkg.FindObject<UTexture2D>(n.obj);
            if (tex == null) { Fail(n.pkg, n.obj, "texture object not found"); continue; }
            var mip = tex.MipMaps?.Where(m => m?.ImageBitmap != null).OrderByDescending(m => m.Width * m.Height).FirstOrDefault();
            if (mip == null) { Fail(n.pkg, n.obj, "no decodable mip (format " + tex.ImageFormat + ")"); continue; }
            var dir = Path.Combine(outDir, n.pkg); Directory.CreateDirectory(dir);
            // copy to a fresh ARGB bitmap, as the editor does, then save PNG
            using var bmp = new System.Drawing.Bitmap(mip.ImageBitmap);
            bmp.Save(Path.Combine(dir, n.obj + ".png"), ImageFormat.Png);
            ok++;
        }
        catch (Exception e) { Fail(n.pkg, n.obj, "export error: " + e.GetType().Name + " " + e.Message.Split('\n')[0]); }
    }
    try { pkg.Dispose(); } catch { }
}
Directory.CreateDirectory(outDir);
File.WriteAllLines(Path.Combine(outDir, "_failures.log"), fails);
Console.WriteLine($"exported: {ok} / {names.Count}; failed: {fails.Count}");
foreach (var kv in reasons.OrderByDescending(k => k.Value)) Console.WriteLine($"  {kv.Value}\t{kv.Key}");
return 0;



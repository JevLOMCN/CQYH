using System.Text.Json;
using System.Text.RegularExpressions;

namespace Wushuang.Launcher.Core;

public static class SevenProfessionProfile
{
    private static readonly Lazy<Dictionary<string, string[]>> Reference = new(() =>
    {
        using var stream = typeof(SevenProfessionProfile).Assembly.GetManifestResourceStream("Wushuang.Launcher.ClientProfile.ProfessionalConfig7.json")
            ?? throw new InvalidDataException("缺少内嵌七职业界面参考。");
        var data = JsonSerializer.Deserialize<Dictionary<string, string[]>>(stream)
            ?? throw new InvalidDataException("内嵌七职业参考无效。");
        if (data.Count != 14 || data.Values.Any(v => v.Length != 7)) throw new InvalidDataException("内嵌七职业数组不完整。");
        return data;
    });

    public static string RepairText(string text)
    {
        var headers = Regex.Matches(text, @"(?im)^[ \t]*\[[^\r\n]+\][ \t]*\r?$");
        var indices = Enumerable.Range(0, headers.Count).Where(i => headers[i].Value.Trim().Equals("[ProfessionalConfig]", StringComparison.OrdinalIgnoreCase)).ToArray();
        if (indices.Length != 1) throw new InvalidDataException("职业界面配置段缺失或重复，未覆盖现有配置。");
        var index = indices[0]; var start = headers[index].Index + headers[index].Length;
        var end = index + 1 < headers.Count ? headers[index + 1].Index : text.Length;
        var section = text[start..end];
        var edits = new List<(int Start, int Length, string Text)>();
        foreach (var (key, expected) in Reference.Value)
        {
            var matches = Regex.Matches(section, @"^(?<prefix>[ \t]*[+.]?" + Regex.Escape(key) + @"[ \t]*=[ \t]*)(?<value>[^\r\n]*)(?<eol>\r\n|\n|$)",
                RegexOptions.Multiline | RegexOptions.IgnoreCase | RegexOptions.CultureInvariant);
            if (matches.Count is < 6 or > 7 || Enumerable.Range(0, 6).Any(i => matches[i].Groups["value"].Value.Trim() != expected[i]))
                throw new InvalidDataException("职业数组 " + key + " 与配套参考不一致，未覆盖前六职业。");
            if (matches.Count == 6)
            {
                var last = matches[5]; var eol = last.Groups["eol"].Value;
                var newline = eol.Length > 0 ? eol : text.Contains("\r\n", StringComparison.Ordinal) ? "\r\n" : "\n";
                var addition = (eol.Length == 0 ? newline : "") + last.Groups["prefix"].Value + expected[6] + (eol.Length > 0 ? eol : "");
                edits.Add((start + last.Index + last.Length, 0, addition));
            }
            else
            {
                var value = matches[6].Groups["value"]; var trimmed = value.Value.TrimEnd();
                if (trimmed != expected[6]) edits.Add((start + value.Index, value.Length, expected[6] + value.Value[trimmed.Length..]));
            }
        }
        foreach (var edit in edits.OrderByDescending(e => e.Start)) text = text[..edit.Start] + edit.Text + text[(edit.Start + edit.Length)..];
        return text;
    }
}

using System.Text.RegularExpressions;

namespace Wushuang.Launcher.Core;

public static class LogRedactor
{
    public static string HideServerAddresses(string text, IEnumerable<ServerEndpoint> endpoints)
    {
        var list = endpoints.ToArray();
        foreach (var token in list
                     .SelectMany(static e => new[] { e.ToString(), e.Host, e.Host.Trim('[', ']') })
                     .Where(static s => s.Length > 0)
                     .Distinct(StringComparer.OrdinalIgnoreCase)
                     .OrderByDescending(static s => s.Length))
        {
            text = text.Replace(token, "[服务器地址已隐藏]", StringComparison.OrdinalIgnoreCase);
        }

        text = Regex.Replace(
            text,
            @"(?<![\w.])(?:\d{1,3}\.){3}\d{1,3}(?::\d{1,5})?(?![\w.])|\[[0-9a-fA-F:.%]+\](?::\d{1,5})?",
            "[服务器地址已隐藏]",
            RegexOptions.CultureInvariant,
            TimeSpan.FromMilliseconds(100));

        foreach (var port in list.Select(static e => e.Port).Distinct())
        {
            text = Regex.Replace(
                text,
                @"((?:端口|port)\s*[:：=]?\s*)" + port + @"(?!\d)",
                "$1[已隐藏]",
                RegexOptions.IgnoreCase | RegexOptions.CultureInvariant,
                TimeSpan.FromMilliseconds(100));
        }

        return text;
    }
}

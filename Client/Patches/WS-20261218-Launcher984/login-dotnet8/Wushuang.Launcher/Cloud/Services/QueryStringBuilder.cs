using System.Collections.Specialized;
using System.Text;

namespace LanzouDownloader.Services;

internal static class QueryStringUtil
{
    public static NameValueCollection Create() => new NameValueCollection(StringComparer.OrdinalIgnoreCase);

    public static NameValueCollection Parse(string? query)
    {
        var result = Create();
        if (string.IsNullOrWhiteSpace(query))
            return result;

        var q = query.StartsWith('?') ? query[1..] : query;
        foreach (var part in q.Split('&', StringSplitOptions.RemoveEmptyEntries))
        {
            var idx = part.IndexOf('=');
            if (idx < 0)
            {
                result[Uri.UnescapeDataString(part)] = string.Empty;
                continue;
            }

            var key = Uri.UnescapeDataString(part[..idx]);
            var value = Uri.UnescapeDataString(part[(idx + 1)..]);
            result[key] = value;
        }

        return result;
    }

    public static string ToQuery(NameValueCollection query)
    {
        var sb = new StringBuilder();
        foreach (string? key in query.AllKeys)
        {
            if (string.IsNullOrEmpty(key))
                continue;
            var value = query[key] ?? string.Empty;
            if (sb.Length > 0)
                sb.Append('&');
            sb.Append(Uri.EscapeDataString(key));
            sb.Append('=');
            sb.Append(Uri.EscapeDataString(value));
        }

        return sb.ToString();
    }
}

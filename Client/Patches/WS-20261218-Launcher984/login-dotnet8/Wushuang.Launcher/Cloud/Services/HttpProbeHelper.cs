using System.Net;
using System.Net.Http.Headers;
using LanzouDownloader.Models;
using LanzouDownloader.Options;
using LanzouDownloader.Security;
using Microsoft.Extensions.Options;

namespace LanzouDownloader.Services;

public sealed class HttpProbeHelper
{
    private readonly IHttpClientFactory _httpClientFactory;
    private readonly IOptionsMonitor<DownloaderOptions> _options;
    private readonly ILogger<HttpProbeHelper> _logger;

    public HttpProbeHelper(
        IHttpClientFactory httpClientFactory,
        IOptionsMonitor<DownloaderOptions> options,
        ILogger<HttpProbeHelper> logger)
    {
        _httpClientFactory = httpClientFactory;
        _options = options;
        _logger = logger;
    }

    public async Task<ResolvedDownloadTarget> ProbeDirectUrlAsync(
        string initialUrl,
        IReadOnlyDictionary<string, string>? headers,
        CancellationToken cancellationToken)
    {
        var opts = _options.CurrentValue;
        var allowLoopback = opts.Network.AllowLoopbackForTesting;
        var maxHops = Math.Clamp(opts.Network.MaxRedirectHops, 1, 16);
        var client = _httpClientFactory.CreateClient("NoRedirect");

        var currentUri = await UrlSecurityValidator.ValidateExternalHttpUrlAsync(initialUrl, allowLoopback, cancellationToken);

        for (int hop = 0; hop < maxHops; hop++)
        {
            using var headReq = CreateRequest(HttpMethod.Head, currentUri, headers, opts.Parser.UserAgent);
            using var headResp = await client.SendAsync(headReq, HttpCompletionOption.ResponseHeadersRead, cancellationToken);

            if (IsRedirect(headResp.StatusCode) && headResp.Headers.Location != null)
            {
                currentUri = await ResolveAndValidateRedirectAsync(currentUri, headResp.Headers.Location, allowLoopback, cancellationToken);
                continue;
            }

            if (headResp.IsSuccessStatusCode)
            {
                var target = BuildTargetFromResponse(currentUri, headResp, headers);
                // If HEAD did not reveal Accept-Ranges or Content-Length, probe bytes=0-0
                if (target.ExactSizeBytes == null || target.AcceptRanges == null)
                {
                    return await ProbeRangeZeroAsync(client, currentUri, headers, opts.Parser.UserAgent, allowLoopback, maxHops - hop, cancellationToken);
                }
                return target;
            }

            // Many CDNs reject HEAD (403/405/501) while allowing GET Range: bytes=0-0
            if (headResp.StatusCode is HttpStatusCode.MethodNotAllowed or HttpStatusCode.NotImplemented or HttpStatusCode.Forbidden or HttpStatusCode.BadRequest)
            {
                return await ProbeRangeZeroAsync(client, currentUri, headers, opts.Parser.UserAgent, allowLoopback, maxHops - hop, cancellationToken);
            }

            throw new HttpRequestException($"探测直链失败，HTTP {(int)headResp.StatusCode} ({headResp.StatusCode})", null, headResp.StatusCode);
        }

        throw new InvalidOperationException("直链重定向次数过多");
    }

    private async Task<ResolvedDownloadTarget> ProbeRangeZeroAsync(
        HttpClient client,
        Uri currentUri,
        IReadOnlyDictionary<string, string>? headers,
        string userAgent,
        bool allowLoopback,
        int remainingHops,
        CancellationToken cancellationToken)
    {
        for (int hop = 0; hop < Math.Max(1, remainingHops); hop++)
        {
            using var req = CreateRequest(HttpMethod.Get, currentUri, headers, userAgent);
            req.Headers.Range = new RangeHeaderValue(0, 0);

            using var resp = await client.SendAsync(req, HttpCompletionOption.ResponseHeadersRead, cancellationToken);
            if (IsRedirect(resp.StatusCode) && resp.Headers.Location != null)
            {
                currentUri = await ResolveAndValidateRedirectAsync(currentUri, resp.Headers.Location, allowLoopback, cancellationToken);
                continue;
            }

            if (!resp.IsSuccessStatusCode && resp.StatusCode != HttpStatusCode.PartialContent)
            {
                throw new HttpRequestException($"探测 Range 失败，HTTP {(int)resp.StatusCode} ({resp.StatusCode})", null, resp.StatusCode);
            }

            return BuildTargetFromResponse(currentUri, resp, headers);
        }

        throw new InvalidOperationException("Range 探测重定向次数过多");
    }

    public static async Task<Uri> ResolveAndValidateRedirectAsync(
        Uri baseUri,
        Uri location,
        bool allowLoopback,
        CancellationToken cancellationToken)
    {
        var nextUri = location.IsAbsoluteUri ? location : new Uri(baseUri, location);
        return await UrlSecurityValidator.ValidateExternalHttpUrlAsync(nextUri.ToString(), allowLoopback, cancellationToken);
    }

    public static bool IsRedirect(HttpStatusCode statusCode) =>
        statusCode is HttpStatusCode.MovedPermanently
            or HttpStatusCode.Found
            or HttpStatusCode.SeeOther
            or HttpStatusCode.TemporaryRedirect
            or HttpStatusCode.PermanentRedirect;

    public static ResolvedDownloadTarget BuildTargetFromResponse(
        Uri finalUri,
        HttpResponseMessage response,
        IReadOnlyDictionary<string, string>? headers)
    {
        long? totalBytes = null;
        bool? acceptRanges = null;

        if (response.StatusCode == HttpStatusCode.PartialContent)
        {
            acceptRanges = true;
            if (response.Content.Headers.ContentRange?.Length is long crLen)
                totalBytes = crLen;
        }
        else if (response.Content.Headers.ContentLength is long cl)
        {
            totalBytes = cl;
        }

        if (acceptRanges == null && response.Headers.AcceptRanges.Count > 0)
        {
            if (response.Headers.AcceptRanges.Any(v => string.Equals(v, "bytes", StringComparison.OrdinalIgnoreCase)))
                acceptRanges = true;
            else if (response.Headers.AcceptRanges.Any(v => string.Equals(v, "none", StringComparison.OrdinalIgnoreCase)))
                acceptRanges = false;
        }

        string? etag = response.Headers.ETag?.ToString();
        DateTimeOffset? lastModified = response.Content.Headers.LastModified;
        var checksum = ExtractServerChecksum(response);

        var target = new ResolvedDownloadTarget
        {
            DirectUrl = finalUri.ToString(),
            ExactSizeBytes = totalBytes,
            ETag = etag,
            LastModified = lastModified,
            AcceptRanges = acceptRanges,
            ServerChecksum = checksum
        };

        if (headers != null)
        {
            foreach (var kv in headers)
                target.RequiredHeaders[kv.Key] = kv.Value;
        }

        return target;
    }

    public static ServerChecksumInfo? ExtractServerChecksum(HttpResponseMessage response)
    {
        // Prefer SHA256 if provided, then MD5
        if (TryGetHeader(response, "X-Checksum-Sha256", out var sha256) ||
            TryGetHeader(response, "X-Amz-Checksum-Sha256", out sha256) ||
            TryGetHeader(response, "X-Goog-Hash", out sha256) && sha256.Contains("sha256="))
        {
            return new ServerChecksumInfo
            {
                Algorithm = "SHA256",
                Value = NormalizeChecksumHexOrBase64(sha256, 32),
                SourceHeader = "X-Checksum-Sha256"
            };
        }

        if (TryGetHeader(response, "X-Checksum-Md5", out var md5Header) ||
            TryGetHeader(response, "X-OSS-Meta-Md5", out md5Header))
        {
            return new ServerChecksumInfo
            {
                Algorithm = "MD5",
                Value = NormalizeChecksumHexOrBase64(md5Header, 16),
                SourceHeader = "X-Checksum-Md5"
            };
        }

        if (response.Content.Headers.ContentMD5 is { Length: 16 } md5Bytes)
        {
            return new ServerChecksumInfo
            {
                Algorithm = "MD5",
                Value = Convert.ToHexString(md5Bytes).ToLowerInvariant(),
                SourceHeader = "Content-MD5"
            };
        }

        if (TryGetHeader(response, "Content-MD5", out var rawContentMd5))
        {
            return new ServerChecksumInfo
            {
                Algorithm = "MD5",
                Value = NormalizeChecksumHexOrBase64(rawContentMd5, 16),
                SourceHeader = "Content-MD5"
            };
        }

        return null;
    }

    private static string NormalizeChecksumHexOrBase64(string raw, int expectedBytes)
    {
        var trimmed = raw.Trim().Trim('"');
        if (trimmed.Length == expectedBytes * 2 && trimmed.All(Uri.IsHexDigit))
            return trimmed.ToLowerInvariant();

        try
        {
            var bytes = Convert.FromBase64String(trimmed);
            if (bytes.Length == expectedBytes)
                return Convert.ToHexString(bytes).ToLowerInvariant();
        }
        catch (FormatException)
        {
        }

        return trimmed.ToLowerInvariant();
    }

    private static bool TryGetHeader(HttpResponseMessage resp, string name, out string value)
    {
        if (resp.Headers.TryGetValues(name, out var vals))
        {
            var first = vals.FirstOrDefault();
            if (!string.IsNullOrWhiteSpace(first))
            {
                value = first;
                return true;
            }
        }
        if (resp.Content.Headers.TryGetValues(name, out var cvals))
        {
            var first = cvals.FirstOrDefault();
            if (!string.IsNullOrWhiteSpace(first))
            {
                value = first;
                return true;
            }
        }
        value = string.Empty;
        return false;
    }

    private static HttpRequestMessage CreateRequest(
        HttpMethod method,
        Uri uri,
        IReadOnlyDictionary<string, string>? headers,
        string userAgent)
    {
        var req = new HttpRequestMessage(method, uri);
        req.Headers.TryAddWithoutValidation("User-Agent", userAgent);
        if (headers != null)
        {
            foreach (var kv in headers)
            {
                req.Headers.TryAddWithoutValidation(kv.Key, kv.Value);
            }
        }
        return req;
    }
}

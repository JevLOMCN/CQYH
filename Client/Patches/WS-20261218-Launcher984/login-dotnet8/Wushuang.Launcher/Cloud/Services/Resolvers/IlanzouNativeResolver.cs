using System.Net;
using System.Text.Json;
using LanzouDownloader.Models;
using LanzouDownloader.Options;
using LanzouDownloader.Security;
using Microsoft.Extensions.Options;

namespace LanzouDownloader.Services.Resolvers;

public sealed class IlanzouNativeResolver : ILanzouShareResolver
{
    private const string ApiBase = "https://apiw.ilanzou.com";
    private const string OriginUrl = "https://www.ilanzou.com";

    private readonly IHttpClientFactory _httpClientFactory;
    private readonly HttpProbeHelper _probeHelper;
    private readonly HostRateLimiter _rateLimiter;
    private readonly IBrowserAssistResolver _browserAssist;
    private readonly IOptionsMonitor<DownloaderOptions> _options;
    private readonly ILogger<IlanzouNativeResolver> _logger;

    private readonly SemaphoreSlim _uuidLock = new(1, 1);
    private string? _cachedUuid;

    public IlanzouNativeResolver(
        IHttpClientFactory httpClientFactory,
        HttpProbeHelper probeHelper,
        HostRateLimiter rateLimiter,
        IBrowserAssistResolver browserAssist,
        IOptionsMonitor<DownloaderOptions> options,
        ILogger<IlanzouNativeResolver> logger)
    {
        _httpClientFactory = httpClientFactory;
        _probeHelper = probeHelper;
        _rateLimiter = rateLimiter;
        _browserAssist = browserAssist;
        _options = options;
        _logger = logger;
    }

    internal Func<string, bool>? IncludeDirectory { get; set; }
    private int _listedFiles;
    internal int ListedFiles => Volatile.Read(ref _listedFiles);

    public bool CanHandle(Uri uri)
    {
        var host = uri.Host;
        return host.Equals("ilanzou.com", StringComparison.OrdinalIgnoreCase) ||
               host.EndsWith(".ilanzou.com", StringComparison.OrdinalIgnoreCase);
    }

    public async Task<ShareResolveResult> ResolveShareAsync(
        Uri shareUri,
        string? passcode,
        bool probeDirectUrls,
        CancellationToken cancellationToken)
    {
        Volatile.Write(ref _listedFiles, 0);
        var (shareKey, urlCode) = ExtractShareKeyAndCode(shareUri);
        var effectiveCode = string.IsNullOrWhiteSpace(passcode) ? urlCode : passcode.Trim();
        var canonicalShareUrl = $"{OriginUrl}/s/{shareKey}";

        var uuid = await GetOrFetchUuidAsync(cancellationToken);
        using var recommendDoc = await PostApiAsync("/unproved/recommend/list", new Dictionary<string, string?>
        {
            ["uuid"] = uuid,
            ["shareId"] = shareKey,
            ["type"] = "0",
            ["offset"] = "1",
            ["limit"] = "60",
            ["code"] = string.IsNullOrWhiteSpace(effectiveCode) ? null : effectiveCode
        }, cancellationToken);

        var root = recommendDoc.RootElement;
        var apiCode = GetInt(root, "code");
        if (apiCode != 200)
        {
            var msg = GetString(root, "msg") ?? $"蓝奏云优享版接口返回错误 ({apiCode})";
            throw new InvalidOperationException(msg);
        }

        var status = GetInt(root, "status");
        var list = root.TryGetProperty("list", out var listProp) && listProp.ValueKind == JsonValueKind.Array
            ? listProp
            : default;

        if (status == 2)
        {
            return new ShareResolveResult
            {
                Provider = LanzouProviderKind.Ilanzou,
                ShareUrl = canonicalShareUrl,
                ShareTitle = "蓝奏云优享版加密分享",
                RequiresPasscode = true,
                Message = string.IsNullOrWhiteSpace(effectiveCode)
                    ? "该分享需要提取码，请输入提取码后重新解析。"
                    : "提取码错误，请核对后重试。"
            };
        }

        if (list.ValueKind != JsonValueKind.Array || list.GetArrayLength() == 0)
        {
            throw new InvalidOperationException("分享不存在、已过期或已取消分享。");
        }

        var firstShare = list[0];
        var sharerUserId = GetScalarString(firstShare, "userId");
        var shareTitle = GetScalarString(firstShare, "shareDesc");
        if (string.IsNullOrWhiteSpace(shareTitle))
            shareTitle = $"蓝奏云优享版分享 ({shareKey})";

        var files = new List<ShareFileItem>();
        var visitedFolders = new HashSet<string>(StringComparer.Ordinal);
        bool isFolder = false;

        if (firstShare.TryGetProperty("fileList", out var fileListProp) && fileListProp.ValueKind == JsonValueKind.Array)
        {
            var rootCount = fileListProp.GetArrayLength();
            if (rootCount > 1)
                isFolder = true;

            foreach (var item in fileListProp.EnumerateArray())
            {
                var fileType = GetInt(item, "fileType");
                if (fileType == 2)
                {
                    isFolder = true;
                    var folderId = GetScalarString(item, "folderId");
                    var folderName = PathSanitizer.SanitizeSegment(GetScalarString(item, "folderName"), "folder");
                    if (rootCount == 1 && !string.IsNullOrWhiteSpace(folderName))
                        shareTitle = folderName;

                    if (!string.IsNullOrWhiteSpace(folderId))
                    {
                        var baseRel = rootCount == 1 ? string.Empty : folderName;
                        await TraverseFolderAsync(
                            shareKey,
                            canonicalShareUrl,
                            sharerUserId,
                            folderId,
                            baseRel,
                            effectiveCode,
                            uuid,
                            files,
                            visitedFolders,
                            depth: 0,
                            cancellationToken);
                    }
                }
                else
                {
                    var parsed = ParseFileElement(item, string.Empty, canonicalShareUrl, shareKey, sharerUserId);
                    if (parsed != null)
                    {
                        if (rootCount == 1 && !isFolder)
                            shareTitle = parsed.FileName;
                        files.Add(parsed);
                    }
                }
            }
        }

        if (files.Count == 0 && !isFolder)
        {
            // Fallback: try /unproved/share/list directly at root
            await TraverseFolderAsync(
                shareKey,
                canonicalShareUrl,
                sharerUserId,
                folderId: null,
                relativeDir: string.Empty,
                effectiveCode,
                uuid,
                files,
                visitedFolders,
                depth: 0,
                cancellationToken);
        }

        if (probeDirectUrls && files.Count > 0)
        {
            await PopulateDirectUrlsAsync(files, effectiveCode, cancellationToken);
        }

        return new ShareResolveResult
        {
            Provider = LanzouProviderKind.Ilanzou,
            ShareUrl = canonicalShareUrl,
            ShareTitle = shareTitle,
            RequiresPasscode = false,
            IsFolder = isFolder || files.Count > 1,
            Files = files
        };
    }

    public async Task<ResolvedDownloadTarget> ResolveDirectDownloadAsync(
        ShareFileItem item,
        string? passcode,
        CancellationToken cancellationToken)
    {
        var shareUri = new Uri(item.SourceShareUrl);
        var (shareKey, urlCode) = ExtractShareKeyAndCode(shareUri);
        var effectiveCode = string.IsNullOrWhiteSpace(passcode) ? urlCode : passcode.Trim();

        var sharerUserId = item.SharerUserId;
        var uuid = await GetOrFetchUuidAsync(cancellationToken);

        if (string.IsNullOrWhiteSpace(sharerUserId))
        {
            // Re-fetch recommend/list to obtain sharerUserId required by downloadId
            var recommendDoc = await PostApiAsync("/unproved/recommend/list", new Dictionary<string, string?>
            {
                ["uuid"] = uuid,
                ["shareId"] = shareKey,
                ["type"] = "0",
                ["offset"] = "1",
                ["limit"] = "60",
                ["code"] = string.IsNullOrWhiteSpace(effectiveCode) ? null : effectiveCode
            }, cancellationToken);

            if (recommendDoc.RootElement.TryGetProperty("list", out var listProp) &&
                listProp.ValueKind == JsonValueKind.Array &&
                listProp.GetArrayLength() > 0)
            {
                sharerUserId = GetScalarString(listProp[0], "userId");
            }
        }

        var directLocation = await RequestRedirectLocationAsync(item.FileId, sharerUserId ?? string.Empty, shareKey, uuid, cancellationToken);

        if (string.IsNullOrWhiteSpace(directLocation) && _options.CurrentValue.Parser.EnablePlaywrightFallback)
        {
            _logger.LogInformation("Native ilanzou redirect failed for file {FileId}; trying Playwright assist.", item.FileId);
            directLocation = await _browserAssist.TryCaptureRedirectLocationAsync(item.SourceShareUrl, effectiveCode, cancellationToken);
        }

        if (string.IsNullOrWhiteSpace(directLocation))
            throw new InvalidOperationException("未能获取蓝奏云优享版下载直链。");

        var headers = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase)
        {
            ["Referer"] = $"{OriginUrl}/"
        };

        return await _probeHelper.ProbeDirectUrlAsync(directLocation, headers, cancellationToken);
    }

    private async Task<string> RequestRedirectLocationAsync(
        string fileId,
        string sharerUserId,
        string shareKey,
        string uuid,
        CancellationToken cancellationToken)
    {
        var opts = _options.CurrentValue;
        await _rateLimiter.WaitTurnAsync("apiw.ilanzou.com", opts.Network.MinApiIntervalMs, cancellationToken);

        var nowMs = DateTimeOffset.UtcNow.ToUnixTimeMilliseconds().ToString();
        var downloadId = LanzouCrypto.IlanzouEncryptHexUpper($"{fileId}|{sharerUserId}");
        var auth = LanzouCrypto.IlanzouEncryptHexUpper($"{fileId}|{nowMs}");
        var timestamp = LanzouCrypto.IlanzouEncryptHexUpper(nowMs);

        var query = QueryStringUtil.Create();
        query["downloadId"] = downloadId;
        query["enable"] = "1";
        query["devType"] = "6";
        query["uuid"] = uuid;
        query["timestamp"] = timestamp;
        query["auth"] = auth;
        query["shareId"] = shareKey;

        var targetUrl = $"{ApiBase}/unproved/file/redirect?{QueryStringUtil.ToQuery(query)}";
        var client = _httpClientFactory.CreateClient("NoRedirect");

        using var req = new HttpRequestMessage(HttpMethod.Get, targetUrl);
        req.Headers.TryAddWithoutValidation("Origin", OriginUrl);
        req.Headers.TryAddWithoutValidation("Referer", $"{OriginUrl}/");
        req.Headers.TryAddWithoutValidation("User-Agent", opts.Parser.UserAgent);

        using var resp = await client.SendAsync(req, HttpCompletionOption.ResponseHeadersRead, cancellationToken);
        if (resp.StatusCode == (HttpStatusCode)429)
        {
            _rateLimiter.RegisterRateLimit("apiw.ilanzou.com", resp.Headers);
            throw new HttpRequestException("蓝奏云优享版请求过于频繁 (429)", null, (HttpStatusCode)429);
        }

        if (HttpProbeHelper.IsRedirect(resp.StatusCode) && resp.Headers.Location != null)
        {
            var resolved = await HttpProbeHelper.ResolveAndValidateRedirectAsync(
                new Uri(ApiBase),
                resp.Headers.Location,
                opts.Network.AllowLoopbackForTesting,
                cancellationToken);
            return resolved.ToString();
        }

        var body = await resp.Content.ReadAsStringAsync(cancellationToken);
        if (!string.IsNullOrWhiteSpace(body) && body.TrimStart().StartsWith('{'))
        {
            using var doc = JsonDocument.Parse(body);
            var code = GetInt(doc.RootElement, "code");
            if (code == 200)
            {
                var url = GetScalarString(doc.RootElement, "url");
                if (string.IsNullOrWhiteSpace(url) && doc.RootElement.TryGetProperty("data", out var dataProp))
                    url = GetScalarString(dataProp, "url");

                if (!string.IsNullOrWhiteSpace(url))
                {
                    var validated = await UrlSecurityValidator.ValidateExternalHttpUrlAsync(
                        url, opts.Network.AllowLoopbackForTesting, cancellationToken);
                    return validated.ToString();
                }
            }

            var msg = GetString(doc.RootElement, "msg") ?? "蓝奏云优享版未返回下载地址";
            throw new InvalidOperationException($"获取直链失败: {msg} (code={code})");
        }

        throw new InvalidOperationException($"获取直链失败，服务端返回 HTTP {(int)resp.StatusCode}");
    }

    private async Task TraverseFolderAsync(
        string shareKey,
        string canonicalShareUrl,
        string? sharerUserId,
        string? folderId,
        string relativeDir,
        string? effectiveCode,
        string uuid,
        List<ShareFileItem> output,
        HashSet<string> visitedFolders,
        int depth,
        CancellationToken cancellationToken)
    {
        var opts = _options.CurrentValue;
        if (depth > opts.Parser.MaxFolderDepth)
        {
            _logger.LogWarning("Reached MaxFolderDepth ({Depth}) while resolving ilanzou share {ShareKey}.", depth, shareKey);
            return;
        }

        if (!string.IsNullOrWhiteSpace(folderId) && !visitedFolders.Add(folderId))
            return;

        for (int offset = 1; offset <= 200; offset++)
        {
            if (output.Count >= opts.Parser.MaxShareItems)
                break;

            using var doc = await PostApiAsync("/unproved/share/list", new Dictionary<string, string?>
            {
                ["uuid"] = uuid,
                ["shareId"] = shareKey,
                ["folderId"] = string.IsNullOrWhiteSpace(folderId) ? null : folderId,
                ["offset"] = offset.ToString(),
                ["limit"] = "60",
                ["code"] = string.IsNullOrWhiteSpace(effectiveCode) ? null : effectiveCode
            }, cancellationToken);

            var root = doc.RootElement;
            if (GetInt(root, "code") != 200)
            {
                var msg = GetString(root, "msg") ?? "获取文件夹列表失败";
                throw new InvalidOperationException(msg);
            }

            if (!root.TryGetProperty("list", out var listProp) || listProp.ValueKind != JsonValueKind.Array)
                break;

            var count = listProp.GetArrayLength();
            if (count == 0)
                break;

            foreach (var entry in listProp.EnumerateArray())
            {
                if (output.Count >= opts.Parser.MaxShareItems)
                    break;

                var fileType = GetInt(entry, "fileType");
                if (fileType == 2)
                {
                    var childFolderId = GetScalarString(entry, "folderId");
                    var childName = PathSanitizer.SanitizeSegment(GetScalarString(entry, "folderName"), "folder");
                    var childRel = string.IsNullOrEmpty(relativeDir) ? childName : $"{relativeDir}/{childName}";
                    if (!string.IsNullOrWhiteSpace(childFolderId) && (IncludeDirectory?.Invoke(childRel) ?? true))
                    {
                        await TraverseFolderAsync(
                            shareKey,
                            canonicalShareUrl,
                            sharerUserId,
                            childFolderId,
                            childRel,
                            effectiveCode,
                            uuid,
                            output,
                            visitedFolders,
                            depth + 1,
                            cancellationToken);
                    }
                }
                else
                {
                    var parsed = ParseFileElement(entry, relativeDir, canonicalShareUrl, shareKey, sharerUserId);
                    if (parsed != null)
                        output.Add(parsed);
                }
            }

            Volatile.Write(ref _listedFiles, output.Count);
            var totalPage = GetInt(root, "totalPage");
            if ((totalPage > 0 && offset >= totalPage) || (totalPage <= 0 && count < 60))
                break;
        }
    }

    private ShareFileItem? ParseFileElement(
        JsonElement item,
        string relativeDir,
        string canonicalShareUrl,
        string shareKey,
        string? sharerUserId)
    {
        var fileId = GetScalarString(item, "fileId");
        var fileName = GetScalarString(item, "fileName");
        if (string.IsNullOrWhiteSpace(fileId) || string.IsNullOrWhiteSpace(fileName))
            return null;

        var safeName = PathSanitizer.SanitizeSegment(fileName, $"file_{fileId}");
        var relPath = string.IsNullOrEmpty(relativeDir) ? safeName : $"{relativeDir}/{safeName}";

        // ilanzou API reports fileSize in KB
        long sizeKb = GetLong(item, "fileSize");
        long estimatedBytes = sizeKb > 0 && sizeKb <= long.MaxValue / 1024 ? sizeKb * 1024L : 0;

        ServerChecksumInfo? checksum = null;
        var md5 = GetScalarString(item, "fileMd5") ?? GetScalarString(item, "md5");
        var sha256 = GetScalarString(item, "fileSha256") ?? GetScalarString(item, "sha256");
        if (!string.IsNullOrWhiteSpace(sha256))
        {
            checksum = new ServerChecksumInfo { Algorithm = "SHA256", Value = sha256.Trim().ToLowerInvariant(), SourceHeader = "API:sha256" };
        }
        else if (!string.IsNullOrWhiteSpace(md5))
        {
            checksum = new ServerChecksumInfo { Algorithm = "MD5", Value = md5.Trim().ToLowerInvariant(), SourceHeader = "API:md5" };
        }

        return new ShareFileItem
        {
            FileId = fileId,
            FileName = safeName,
            RelativePath = relPath,
            EstimatedSizeBytes = estimatedBytes,
            ServerChecksum = checksum,
            Provider = LanzouProviderKind.Ilanzou,
            SourceShareUrl = canonicalShareUrl,
            ShareKey = shareKey,
            SharerUserId = sharerUserId,
            UpdatedAtText = GetScalarString(item, "updTime")
        };
    }

    private async Task PopulateDirectUrlsAsync(List<ShareFileItem> files, string? passcode, CancellationToken cancellationToken)
    {
        var concurrency = Math.Clamp(_options.CurrentValue.Parser.DirectUrlProbeConcurrency, 1, 6);
        using var gate = new SemaphoreSlim(concurrency, concurrency);

        var tasks = files.Select(async file =>
        {
            await gate.WaitAsync(cancellationToken);
            try
            {
                var target = await ResolveDirectDownloadAsync(file, passcode, cancellationToken);
                file.DirectUrl = target.DirectUrl;
                file.ExactSizeBytes = target.ExactSizeBytes;
                file.ETag = target.ETag;
                file.LastModified = target.LastModified;
                file.AcceptRanges = target.AcceptRanges;
                if (target.ServerChecksum != null)
                    file.ServerChecksum = target.ServerChecksum;
            }
            catch (Exception ex)
            {
                file.DirectResolveError = ex.Message;
                _logger.LogWarning("Direct URL probe failed for {FileName} ({FileId}): {Error}",
                    file.FileName, file.FileId, LogRedactor.Redact(ex.Message));
            }
            finally
            {
                gate.Release();
            }
        });

        await Task.WhenAll(tasks);
    }

    private async Task<string> GetOrFetchUuidAsync(CancellationToken cancellationToken)
    {
        if (!string.IsNullOrEmpty(_cachedUuid))
            return _cachedUuid;

        await _uuidLock.WaitAsync(cancellationToken);
        try
        {
            if (!string.IsNullOrEmpty(_cachedUuid))
                return _cachedUuid;

            try
            {
                var opts = _options.CurrentValue;
                var nowMs = DateTimeOffset.UtcNow.ToUnixTimeMilliseconds().ToString();
                var ts = LanzouCrypto.IlanzouEncryptHexUpper(nowMs);
                var url = $"{ApiBase}/unproved/getUuid?devType=6&devModel=Chrome&extra=2&timestamp={ts}";
                var client = _httpClientFactory.CreateClient("Api");
                using var req = new HttpRequestMessage(HttpMethod.Get, url);
                req.Headers.TryAddWithoutValidation("Origin", OriginUrl);
                req.Headers.TryAddWithoutValidation("Referer", $"{OriginUrl}/");
                req.Headers.TryAddWithoutValidation("User-Agent", opts.Parser.UserAgent);

                using var resp = await client.SendAsync(req, cancellationToken);
                var json = await resp.Content.ReadAsStringAsync(cancellationToken);
                using var doc = JsonDocument.Parse(json);
                var uuid = GetScalarString(doc.RootElement, "uuid");
                if (!string.IsNullOrWhiteSpace(uuid))
                {
                    _cachedUuid = uuid;
                    return _cachedUuid;
                }
            }
            catch (Exception ex)
            {
                _logger.LogWarning("Failed to fetch uuid from ilanzou, generating local uuid: {Error}", LogRedactor.Redact(ex.Message));
            }

            _cachedUuid = Guid.NewGuid().ToString();
            return _cachedUuid;
        }
        finally
        {
            _uuidLock.Release();
        }
    }

    private async Task<JsonDocument> PostApiAsync(
        string path,
        Dictionary<string, string?> extraParams,
        CancellationToken cancellationToken)
    {
        var opts = _options.CurrentValue;
        await _rateLimiter.WaitTurnAsync("apiw.ilanzou.com", opts.Network.MinApiIntervalMs, cancellationToken);

        var nowMs = DateTimeOffset.UtcNow.ToUnixTimeMilliseconds().ToString();
        var query = QueryStringUtil.Create();
        query["devType"] = "6";
        query["devModel"] = "Chrome";
        query["extra"] = "2";
        query["timestamp"] = LanzouCrypto.IlanzouEncryptHexUpper(nowMs);

        foreach (var kv in extraParams)
        {
            if (!string.IsNullOrEmpty(kv.Value))
                query[kv.Key] = kv.Value;
        }

        var url = $"{ApiBase}{path}?{QueryStringUtil.ToQuery(query)}";
        var client = _httpClientFactory.CreateClient("Api");

        using var req = new HttpRequestMessage(HttpMethod.Post, url);
        req.Headers.TryAddWithoutValidation("Origin", OriginUrl);
        req.Headers.TryAddWithoutValidation("Referer", $"{OriginUrl}/");
        req.Headers.TryAddWithoutValidation("Accept", "application/json, text/plain, */*");
        req.Headers.TryAddWithoutValidation("User-Agent", opts.Parser.UserAgent);

        using var resp = await client.SendAsync(req, cancellationToken);
        if (resp.StatusCode == (HttpStatusCode)429)
        {
            _rateLimiter.RegisterRateLimit("apiw.ilanzou.com", resp.Headers);
            throw new HttpRequestException("蓝奏云优享版接口限流 (429)", null, (HttpStatusCode)429);
        }

        var text = await resp.Content.ReadAsStringAsync(cancellationToken);
        try
        {
            return JsonDocument.Parse(text);
        }
        catch (JsonException)
        {
            throw new InvalidOperationException($"蓝奏云优享版接口返回非 JSON 响应 (HTTP {(int)resp.StatusCode})");
        }
    }

    private static (string shareKey, string? code) ExtractShareKeyAndCode(Uri shareUri)
    {
        var segments = shareUri.AbsolutePath.Split('/', StringSplitOptions.RemoveEmptyEntries);
        string shareKey = string.Empty;
        for (int i = 0; i < segments.Length; i++)
        {
            if (segments[i].Equals("s", StringComparison.OrdinalIgnoreCase) && i + 1 < segments.Length)
            {
                shareKey = segments[i + 1];
                break;
            }
        }

        if (string.IsNullOrWhiteSpace(shareKey) && segments.Length > 0)
            shareKey = segments[^1];

        if (string.IsNullOrWhiteSpace(shareKey) || shareKey.Length > 64 || !shareKey.All(c => char.IsLetterOrDigit(c) || c is '-' or '_'))
            throw new ArgumentException("无效的蓝奏云优享版分享链接。");

        var qs = QueryStringUtil.Parse(shareUri.Query);
        var code = qs["code"] ?? qs["pwd"];
        return (shareKey, code);
    }

    private static int GetInt(JsonElement el, string name)
    {
        if (!el.TryGetProperty(name, out var prop))
            return 0;
        if (prop.ValueKind == JsonValueKind.Number && prop.TryGetInt32(out var val))
            return val;
        if (prop.ValueKind == JsonValueKind.String && int.TryParse(prop.GetString(), out val))
            return val;
        return 0;
    }

    private static long GetLong(JsonElement el, string name)
    {
        if (!el.TryGetProperty(name, out var prop))
            return 0;
        if (prop.ValueKind == JsonValueKind.Number && prop.TryGetInt64(out var val))
            return val;
        if (prop.ValueKind == JsonValueKind.String && long.TryParse(prop.GetString(), out val))
            return val;
        return 0;
    }

    private static string? GetString(JsonElement el, string name)
    {
        if (!el.TryGetProperty(name, out var prop))
            return null;
        return prop.ValueKind == JsonValueKind.String ? prop.GetString() : null;
    }

    private static string? GetScalarString(JsonElement el, string name)
    {
        if (!el.TryGetProperty(name, out var prop))
            return null;
        return prop.ValueKind switch
        {
            JsonValueKind.String => prop.GetString(),
            JsonValueKind.Number => prop.GetRawText(),
            _ => null
        };
    }
}

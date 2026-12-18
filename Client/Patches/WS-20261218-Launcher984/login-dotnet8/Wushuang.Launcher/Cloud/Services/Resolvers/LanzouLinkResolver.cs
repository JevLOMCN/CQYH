using LanzouDownloader.Models;
using LanzouDownloader.Options;
using LanzouDownloader.Security;
using Microsoft.Extensions.Options;

namespace LanzouDownloader.Services.Resolvers;

public sealed class LanzouLinkResolver
{
    private readonly IEnumerable<ILanzouShareResolver> _resolvers;
    private readonly IOptionsMonitor<DownloaderOptions> _options;

    public LanzouLinkResolver(
        IEnumerable<ILanzouShareResolver> resolvers,
        IOptionsMonitor<DownloaderOptions> options)
    {
        _resolvers = resolvers;
        _options = options;
    }

    internal int ListedFiles => _resolvers.OfType<IlanzouNativeResolver>().FirstOrDefault()?.ListedFiles ?? 0;

    public async Task<ShareResolveResult> ResolveShareAsync(
        string rawUrl,
        string? passcode,
        bool probeDirectUrls,
        CancellationToken cancellationToken)
    {
        var uri = await UrlSecurityValidator.ValidateExternalHttpUrlAsync(
            rawUrl, _options.CurrentValue.Network.AllowLoopbackForTesting, cancellationToken);

        var resolver = _resolvers.FirstOrDefault(r => r.CanHandle(uri))
            ?? throw new NotSupportedException($"暂不支持该链接域名 ({uri.Host})，仅支持蓝奏云及蓝奏云优享版链接。");

        return await resolver.ResolveShareAsync(uri, passcode, probeDirectUrls, cancellationToken);
    }

    public async Task<ResolvedDownloadTarget> ResolveDirectDownloadAsync(
        ShareFileItem item,
        string? passcode,
        CancellationToken cancellationToken)
    {
        var uri = await UrlSecurityValidator.ValidateExternalHttpUrlAsync(
            item.SourceShareUrl, _options.CurrentValue.Network.AllowLoopbackForTesting, cancellationToken);

        var resolver = _resolvers.FirstOrDefault(r => r.CanHandle(uri))
            ?? throw new NotSupportedException($"暂不支持该链接域名 ({uri.Host})。");

        return await resolver.ResolveDirectDownloadAsync(item, passcode, cancellationToken);
    }
}

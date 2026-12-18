using LanzouDownloader.Models;

namespace LanzouDownloader.Services.Resolvers;

public interface ILanzouShareResolver
{
    bool CanHandle(Uri uri);
    Task<ShareResolveResult> ResolveShareAsync(Uri shareUri, string? passcode, bool probeDirectUrls, CancellationToken cancellationToken);
    Task<ResolvedDownloadTarget> ResolveDirectDownloadAsync(ShareFileItem item, string? passcode, CancellationToken cancellationToken);
}

public interface IBrowserAssistResolver
{
    Task<string?> TryCaptureRedirectLocationAsync(string pageUrl, string? passcode, CancellationToken cancellationToken);
}

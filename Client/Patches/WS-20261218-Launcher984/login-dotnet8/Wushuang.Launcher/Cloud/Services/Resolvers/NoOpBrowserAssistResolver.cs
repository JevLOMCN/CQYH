namespace LanzouDownloader.Services.Resolvers;

/// <summary>
/// 桌面安装器默认不捆绑 Playwright；保留接口以兼容解析器注入。
/// </summary>
public sealed class NoOpBrowserAssistResolver : IBrowserAssistResolver
{
    public Task<string?> TryCaptureRedirectLocationAsync(
        string pageUrl,
        string? passcode,
        CancellationToken cancellationToken) =>
        Task.FromResult<string?>(null);
}

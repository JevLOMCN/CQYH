namespace LanzouDownloader.Options;

/// <summary>
/// 编译前内部配置。修改后重新编译/发布即可生效；发布包内不对客暴露可改配置文件。
/// </summary>
internal static class CompileTimeConfig
{
    // ========== 编译前修改区（发行配置） ==========

    /// <summary>窗口主标题（Logo 文案）。</summary>
    public const string ProductTitle = "";

    /// <summary>副标题。</summary>
    public const string ProductSubtitle = "";

    /// <summary>
    /// 默认蓝奏 / ilanzou 分享地址。
    /// 改这里后重新编译发布即可；本机以前为旧地址留下的下载任务不会继续。
    /// </summary>
    public const string DefaultShareUrl = "https://www.ilanzou.com/s/Vary52Pcr";

    /// <summary>提取码；无密码保持 null。</summary>
    public static readonly string? DefaultPasscode = null;

    /// <summary>
    /// 安装目录预填。留空则启动时不填目录，用户点击下载后再选择。
    /// 填写路径也只显示在输入框里，启动时不创建、不检查盘符。
    /// </summary>
    public const string DefaultInstallDirectory = "";

    /// <summary>解析时是否立即探测直链。</summary>
    public const bool ProbeDirectUrls = false; // 文件开始下载时再获取直链，避免大文件夹长时间等待。

    /// <summary>最大并发下载数。</summary>
    public const int MaxConcurrentDownloads = 3;

    /// <summary>HTTP 请求超时（秒）。</summary>
    public const int RequestTimeoutSeconds = 30;

    /// <summary>下载失败最大重试次数。</summary>
    public const int MaxRetries = 5;

    /// <summary>重试基础延迟（毫秒）。</summary>
    public const int RetryBaseDelayMs = 1000;

    /// <summary>同一主机最小 API 间隔（毫秒）。</summary>
    public const int MinApiIntervalMs = 250;

    /// <summary>最大重定向跳数。</summary>
    public const int MaxRedirectHops = 8;

    /// <summary>下载缓冲大小（字节）。</summary>
    public const int DownloadBufferSizeBytes = 65536;

    /// <summary>磁盘安全余量（字节）。</summary>
    public const long DiskSafetyMarginBytes = 100L * 1024 * 1024;

    /// <summary>启动时自动恢复未完成任务。</summary>
    public const bool AutoResumeOnStartup = true;

    /// <summary>文件夹最大递归深度。</summary>
    public const int MaxFolderDepth = 16;

    /// <summary>单次分享最多文件数。</summary>
    public const int MaxShareItems = 2000;

    /// <summary>直链探测并发。</summary>
    public const int DirectUrlProbeConcurrency = 3;

    /// <summary>User-Agent。</summary>
    public const string UserAgent =
        "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/130.0.0.0 Safari/537.36";

    /// <summary>嵌入背景图 WPF 资源路径。</summary>
    public const string BackgroundResourcePackUri = "pack://application:,,,/Assets/bg0.png";

    /// <summary>本地任务状态目录名（位于 %LocalAppData% 下）。</summary>
    public const string LocalDataFolderName = "CQYHInstaller";

    // ========== 工厂 ==========

    public static string ResolveDataDirectory()
    {
        return Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
            LocalDataFolderName,
            "data");
    }

    public static DownloaderOptions CreateOptions(string? installDirectory = null)
    {
        var downloadDir = string.IsNullOrWhiteSpace(installDirectory)
            ? DefaultInstallDirectory
            : installDirectory;

        return new DownloaderOptions
        {
            Auth = new AuthOptions
            {
                Enabled = false
            },
            Storage = new StorageOptions
            {
                DataDirectory = ResolveDataDirectory(),
                DownloadDirectory = downloadDir,
                MaxStorageQuotaBytes = 0,
                DiskSafetyMarginBytes = DiskSafetyMarginBytes,
                AutoResumeOnStartup = AutoResumeOnStartup
            },
            Network = new NetworkOptions
            {
                MaxConcurrentDownloads = MaxConcurrentDownloads,
                RequestTimeoutSeconds = RequestTimeoutSeconds,
                MaxRetries = MaxRetries,
                RetryBaseDelayMs = RetryBaseDelayMs,
                MinApiIntervalMs = MinApiIntervalMs,
                MaxRedirectHops = MaxRedirectHops,
                DownloadBufferSizeBytes = DownloadBufferSizeBytes,
                AllowLoopbackForTesting = false
            },
            Parser = new ParserOptions
            {
                EnablePlaywrightFallback = false,
                MaxFolderDepth = MaxFolderDepth,
                MaxShareItems = MaxShareItems,
                DirectUrlProbeConcurrency = DirectUrlProbeConcurrency,
                UserAgent = UserAgent
            },
            Server = new ServerOptions
            {
                ListenUrl = string.Empty,
                OpenBrowserOnStart = false
            },
            Installer = new InstallerOptions
            {
                RefreshShareBeforeResume = true,
                Title = ProductTitle,
                Subtitle = ProductSubtitle,
                DefaultShareUrl = DefaultShareUrl,
                DefaultPasscode = DefaultPasscode,
                BackgroundImage = BackgroundResourcePackUri,
                Favicon = "pack://application:,,,/Assets/app.png",
                DefaultInstallDirectory = DefaultInstallDirectory,
                ProbeDirectUrls = ProbeDirectUrls
            }
        };
    }
}

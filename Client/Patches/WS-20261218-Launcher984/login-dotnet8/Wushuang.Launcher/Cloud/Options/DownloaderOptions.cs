namespace LanzouDownloader.Options;

public sealed class DownloaderOptions
{
    public const string SectionName = "Downloader";

    public AuthOptions Auth { get; set; } = new();
    public StorageOptions Storage { get; set; } = new();
    public NetworkOptions Network { get; set; } = new();
    public ParserOptions Parser { get; set; } = new();
    public ServerOptions Server { get; set; } = new();
    public InstallerOptions Installer { get; set; } = new();
}

public sealed class InstallerOptions
{
    public bool RefreshShareBeforeResume { get; set; }

    /// <summary>安装器窗口标题。</summary>
    public string Title { get; set; } = "传奇永恒客户端安装器";

    /// <summary>副标题 / 一句说明。</summary>
    public string Subtitle { get; set; } = "选择安装目录后开始下载客户端资源";

    /// <summary>发行包编译进去的分享地址。留空表示不绑定，本机旧任务可以继续。</summary>
    public string DefaultShareUrl { get; set; } = string.Empty;

    /// <summary>可选提取码；无密码留空。</summary>
    public string? DefaultPasscode { get; set; }

    /// <summary>UI 背景图路径（相对 wwwroot，或以 http(s)/绝对路径提供）。</summary>
    public string BackgroundImage { get; set; } = "/img/bg0.png";

    /// <summary>浏览器页签 / 窗口图标。</summary>
    public string Favicon { get; set; } = "/img/app.png";

    /// <summary>安装目录预填。留空表示启动时不指定目录。</summary>
    public string DefaultInstallDirectory { get; set; } = string.Empty;

    /// <summary>解析时是否立即探测直链。</summary>
    public bool ProbeDirectUrls { get; set; } = true;
}

public sealed class AuthOptions
{
    public bool Enabled { get; set; } = true;
    public string Username { get; set; } = "admin";
    public string Password { get; set; } = "Lanzou@2026";
    public int SessionHours { get; set; } = 24;
}

public sealed class StorageOptions
{
    public string DataDirectory { get; set; } = "data";
    public string DownloadDirectory { get; set; } = "downloads";
    public long MaxStorageQuotaBytes { get; set; } = 0; // 0 = unlimited (still checks DriveInfo free space)
    public long DiskSafetyMarginBytes { get; set; } = 100L * 1024 * 1024; // 100 MB safety margin
    public bool AutoResumeOnStartup { get; set; } = true;
}

public sealed class NetworkOptions
{
    public int MaxConcurrentDownloads { get; set; } = 3;
    public int RequestTimeoutSeconds { get; set; } = 30;
    public int MaxRetries { get; set; } = 5;
    public int RetryBaseDelayMs { get; set; } = 1000;
    public int MinApiIntervalMs { get; set; } = 250;
    public int MaxRedirectHops { get; set; } = 8;
    public int DownloadBufferSizeBytes { get; set; } = 65536;
    public bool AllowLoopbackForTesting { get; set; } = false;
}

public sealed class ParserOptions
{
    public bool EnablePlaywrightFallback { get; set; } = false;
    public int MaxFolderDepth { get; set; } = 16;
    public int MaxShareItems { get; set; } = 2000;
    public int DirectUrlProbeConcurrency { get; set; } = 3;
    public string UserAgent { get; set; } =
        "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/130.0.0.0 Safari/537.36";
}

public sealed class ServerOptions
{
    public string ListenUrl { get; set; } = "http://127.0.0.1:5080";
    public bool OpenBrowserOnStart { get; set; } = true;
}

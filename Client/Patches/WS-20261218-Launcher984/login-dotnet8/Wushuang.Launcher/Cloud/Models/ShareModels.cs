using System.Text.Json.Serialization;

namespace LanzouDownloader.Models;

[JsonConverter(typeof(JsonStringEnumConverter))]
public enum LanzouProviderKind
{
    Unknown = 0,
    Ilanzou = 1,
    ClassicLanzou = 2
}

public sealed record ShareResolveRequest(
    string ShareUrl,
    string? Passcode = null,
    bool ProbeDirectUrls = true);

public sealed class ServerChecksumInfo
{
    public string? Algorithm { get; set; }
    public string? Value { get; set; }
    public string? SourceHeader { get; set; }
}

public sealed class ShareFileItem
{
    public string FileId { get; set; } = string.Empty;
    public string FileName { get; set; } = string.Empty;
    public string RelativePath { get; set; } = string.Empty;
    public long EstimatedSizeBytes { get; set; }
    public long? ExactSizeBytes { get; set; }
    public bool IsSizeExact => ExactSizeBytes.HasValue;
    public long EffectiveSizeBytes => ExactSizeBytes ?? EstimatedSizeBytes;
    public string? DirectUrl { get; set; }
    public string? ETag { get; set; }
    public DateTimeOffset? LastModified { get; set; }
    public bool? AcceptRanges { get; set; }
    public ServerChecksumInfo? ServerChecksum { get; set; }
    public LanzouProviderKind Provider { get; set; }
    public string SourceShareUrl { get; set; } = string.Empty;
    public string ShareKey { get; set; } = string.Empty;
    public string? SharerUserId { get; set; }
    public string? ItemShareTokenUrl { get; set; }
    public string? UpdatedAtText { get; set; }
    public string? DirectResolveError { get; set; }
}

public sealed class ShareResolveResult
{
    public LanzouProviderKind Provider { get; set; }
    public string ShareUrl { get; set; } = string.Empty;
    public string ShareTitle { get; set; } = string.Empty;
    public bool RequiresPasscode { get; set; }
    public bool IsFolder { get; set; }
    public string? Message { get; set; }
    public List<ShareFileItem> Files { get; set; } = new();
}

public sealed class ResolvedDownloadTarget
{
    public string DirectUrl { get; set; } = string.Empty;
    public long? ExactSizeBytes { get; set; }
    public string? ETag { get; set; }
    public DateTimeOffset? LastModified { get; set; }
    public bool? AcceptRanges { get; set; }
    public ServerChecksumInfo? ServerChecksum { get; set; }
    public Dictionary<string, string> RequiredHeaders { get; set; } = new(StringComparer.OrdinalIgnoreCase);
}

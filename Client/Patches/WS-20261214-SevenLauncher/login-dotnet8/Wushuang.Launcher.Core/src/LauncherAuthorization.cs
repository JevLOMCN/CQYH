using System.Globalization;
using System.Security.Cryptography;
using System.Text;

namespace Wushuang.Launcher.Core;

public sealed class LauncherAuthorization : IDisposable
{
    public const string EnvironmentName = "WSCY_LAUNCH_TOKEN";
    public const int MaximumAgeSeconds = 300;
    private const string EventPrefix = @"Local\Wushuang.Launch.";

    private readonly EventWaitHandle _event;

    private LauncherAuthorization(string token, string eventName, EventWaitHandle waitHandle)
    {
        Token = token;
        EventName = eventName;
        _event = waitHandle;
    }

    public string Token { get; }
    public string EventName { get; }

    public static LauncherAuthorization Create(string key)
    {
        EnsureKey(key);
        for (var i = 0; i < 8; i++)
        {
            var nonce = Convert.ToHexString(RandomNumberGenerator.GetBytes(16));
            var eventName = EventPrefix + nonce;
            var handle = new EventWaitHandle(true, EventResetMode.AutoReset, eventName, out var createdNew);
            if (!createdNew)
            {
                handle.Dispose();
                continue;
            }

            var ts = DateTimeOffset.UtcNow.ToUnixTimeSeconds();
            var pid = Environment.ProcessId;
            var sig = Sign(BuildPayload(ts, pid, nonce), key);
            return new LauncherAuthorization($"1.{ts}.{pid}.{nonce}.{sig}", eventName, handle);
        }

        throw new IOException("无法创建游戏启动凭证，请重新启动登录器。");
    }

    public static bool VerifySignature(string token, string key, int expectedParentPid, DateTimeOffset now)
    {
        try
        {
            EnsureKey(key);
            if (string.IsNullOrEmpty(token))
                return false;

            var parts = token.Split('.');
            if (parts.Length != 5
                || parts[0] != "1"
                || !long.TryParse(parts[1], NumberStyles.None, CultureInfo.InvariantCulture, out var ts)
                || !int.TryParse(parts[2], NumberStyles.None, CultureInfo.InvariantCulture, out var pid)
                || ts <= 0
                || pid <= 0
                || pid != expectedParentPid
                || parts[3].Length != 32
                || parts[4].Length != 64)
            {
                return false;
            }

            _ = Convert.FromHexString(parts[3]);
            var sig = Convert.FromHexString(parts[4]);
            var unix = now.ToUnixTimeSeconds();
            if (ts < unix - MaximumAgeSeconds || ts > unix + MaximumAgeSeconds)
                return false;

            var expected = Convert.FromHexString(Sign(BuildPayload(ts, pid, parts[3]), key));
            return CryptographicOperations.FixedTimeEquals(sig, expected);
        }
        catch
        {
            return false;
        }
    }

    private static string BuildPayload(long ts, int pid, string nonce) =>
        $"WSLAUNCH|1|{ts.ToString(CultureInfo.InvariantCulture)}|{pid.ToString(CultureInfo.InvariantCulture)}|{nonce}";

    private static string Sign(string payload, string key)
    {
        using var hmac = new HMACSHA256(Encoding.UTF8.GetBytes(key));
        return Convert.ToHexString(hmac.ComputeHash(Encoding.ASCII.GetBytes(payload)));
    }

    private static void EnsureKey(string key)
    {
        if (string.IsNullOrWhiteSpace(key) || key.Length < 32)
            throw new InvalidOperationException("登录器启动密钥未配置或长度不足，请重新编译登录器。");
    }

    public void Dispose() => _event.Dispose();
}

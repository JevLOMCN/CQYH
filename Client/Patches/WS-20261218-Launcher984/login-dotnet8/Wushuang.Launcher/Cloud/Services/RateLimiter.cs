using System.Collections.Concurrent;
using System.Net;
using System.Net.Http.Headers;

namespace LanzouDownloader.Services;

public sealed class HostRateLimiter
{
    private readonly ConcurrentDictionary<string, HostThrottleState> _hosts = new(StringComparer.OrdinalIgnoreCase);

    private sealed class HostThrottleState
    {
        public SemaphoreSlim Gate { get; } = new(1, 1);
        public DateTimeOffset NextAllowedAt { get; set; } = DateTimeOffset.MinValue;
    }

    public async Task WaitTurnAsync(string host, int minIntervalMs, CancellationToken cancellationToken)
    {
        if (string.IsNullOrWhiteSpace(host))
            return;

        var state = _hosts.GetOrAdd(host, _ => new HostThrottleState());
        await state.Gate.WaitAsync(cancellationToken);
        try
        {
            var now = DateTimeOffset.UtcNow;
            if (state.NextAllowedAt > now)
            {
                var delay = state.NextAllowedAt - now;
                await Task.Delay(delay, cancellationToken);
            }

            state.NextAllowedAt = DateTimeOffset.UtcNow.AddMilliseconds(Math.Max(0, minIntervalMs));
        }
        finally
        {
            state.Gate.Release();
        }
    }

    public void RegisterRateLimit(string host, HttpResponseHeaders headers)
    {
        if (string.IsNullOrWhiteSpace(host))
            return;

        TimeSpan backoff = TimeSpan.FromSeconds(5);
        if (headers.RetryAfter != null)
        {
            if (headers.RetryAfter.Delta.HasValue)
                backoff = headers.RetryAfter.Delta.Value;
            else if (headers.RetryAfter.Date.HasValue)
            {
                var diff = headers.RetryAfter.Date.Value - DateTimeOffset.UtcNow;
                if (diff > TimeSpan.Zero)
                    backoff = diff;
            }
        }

        backoff = TimeSpan.FromMilliseconds(Math.Clamp(backoff.TotalMilliseconds, 500, 60_000));
        var state = _hosts.GetOrAdd(host, _ => new HostThrottleState());
        var target = DateTimeOffset.UtcNow.Add(backoff);
        if (target > state.NextAllowedAt)
            state.NextAllowedAt = target;
    }
}

using System.Collections.Concurrent;
using System.Security.Cryptography;
namespace AccountServer;

// Client wire field is 38 bytes: a 32-hex-character token leaves room for NUL padding.
public sealed class WsTicketStore(TimeSpan ttl, TimeProvider? clock = null)
{
    private sealed record Entry(string User, string Realm, string LauncherSession, DateTimeOffset Expires);
    private readonly ConcurrentDictionary<string, Entry> _entries = new(StringComparer.Ordinal);
    private readonly TimeProvider _clock = clock ?? TimeProvider.System;
    public string Issue(string user, string realm, string launcherSession)
    {
        foreach (var item in _entries)
            if (item.Value.Expires <= _clock.GetUtcNow()) _entries.TryRemove(item.Key, out _);
        if (_entries.Count >= 10000) throw new InvalidOperationException("Too many pending tickets");
        var token = Convert.ToHexString(RandomNumberGenerator.GetBytes(16));
        _entries[token] = new(user, realm, launcherSession, _clock.GetUtcNow().Add(ttl));
        return token;
    }
    public bool TryConsume(string token, string realm, string gameSession, out string user)
    {
        user = "";
        if (token.Length != 32 || token.Any(c => !Uri.IsHexDigit(c)) || gameSession.Length is < 1 or > 80
            || gameSession.Any(c => c < '!' || c > '~')
            || !_entries.TryGetValue(token, out var entry) || entry.Expires <= _clock.GetUtcNow() || entry.Realm != realm)
            return false;
        // Remove that exact entry atomically: concurrent consumers cannot both succeed.
        if (!((ICollection<KeyValuePair<string, Entry>>)_entries).Remove(new(token, entry))) return false;
        user = entry.User;
        return true;
    }
    public void RevokeLauncher(string session)
    {
        foreach (var item in _entries)
            if (item.Value.LauncherSession == session)
                ((ICollection<KeyValuePair<string, Entry>>)_entries).Remove(item);
    }
}

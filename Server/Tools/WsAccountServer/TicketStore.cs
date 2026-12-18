using System.Collections.Concurrent;
using System.Security.Cryptography;
namespace AccountServer;
public sealed class TicketStore(TimeSpan ttl)
{
    private sealed record Entry(string User, string Server, string Session, DateTimeOffset Expires);
    private readonly ConcurrentDictionary<string, Entry> _entries = new(StringComparer.Ordinal);
    public string Issue(string user, string server, string session)
    {
        foreach(var item in _entries)
            if(item.Value.Expires<=DateTimeOffset.UtcNow) _entries.TryRemove(item.Key,out _);
        if(_entries.Count>=10000) throw new InvalidOperationException("Too many pending tickets");
        var token=Convert.ToHexString(RandomNumberGenerator.GetBytes(32));
        _entries[token]=new(user,server,session,DateTimeOffset.UtcNow.Add(ttl));
        return token;
    }
    public bool Consume(string token,string user,string server,string session)
    {
        if(!_entries.TryGetValue(token,out var entry) || entry.Expires<=DateTimeOffset.UtcNow
            || entry.User!=user || entry.Server!=server || entry.Session!=session) return false;
        return ((ICollection<KeyValuePair<string,Entry>>)_entries).Remove(new(token,entry));
    }
}

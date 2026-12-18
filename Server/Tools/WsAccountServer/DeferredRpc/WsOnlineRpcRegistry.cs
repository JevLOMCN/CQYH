namespace AccountServer.DeferredRpc;

internal sealed record WsGateOwner(string Realm, string GateId, string GateBoot);
internal sealed record WsRoleBinding(string LeaseId, ulong Epoch, string Session, long RoleId,
    int ActorId, ulong GsSession, DateTimeOffset Expires);
internal sealed record WsRpcWork(string WorkId, WsGateOwner Owner, WsRoleBinding Binding, WsPluginRequest Request);
internal sealed record WsRpcAdmission(byte Status, string? WorkId = null, byte[]? Response = null);

// Pure in-memory prototype, NOT wired to Program, HTTP, ticket consumption or TCP listeners.
// Every method taking an owner is an INTERNAL trusted-backend operation: a future HTTP adapter
// must authenticate the per-realm BackendKey before constructing owner/identity arguments.
internal sealed class WsOnlineRpcRegistry
{
    private sealed class Login(WsGateOwner owner, string session, string user, DateTimeOffset expires)
    {
        internal readonly WsGateOwner Owner = owner;
        internal readonly string Session = session, User = user;
        internal readonly DateTimeOffset Expires = expires;
        internal ulong HighestEpoch, HighestSequence;
        internal bool Terminal;
        internal WsRoleBinding? Binding;
        internal DateTimeOffset LastAccepted = DateTimeOffset.MinValue;
    }
    private sealed class Work(WsRpcWork value, DateTimeOffset now)
    {
        internal readonly WsRpcWork Value = value;
        internal readonly DateTimeOffset Created = now;
        internal DateTimeOffset Finished;
        internal bool Delivered;
        internal byte[]? Response;
    }
    private readonly object _sync = new();
    private readonly Dictionary<string, Login> _logins = new(StringComparer.Ordinal);
    private readonly Dictionary<string, Work> _work = new(StringComparer.Ordinal);
    private readonly Queue<string> _queue = new();
    private readonly TimeProvider _clock;
    private readonly Func<WsPluginRequest, bool> _allow;
    private readonly int _loginLimit, _workLimit, _queueLimit;
    private static readonly TimeSpan LeaseTime = TimeSpan.FromSeconds(45);
    private static readonly TimeSpan WorkTime = TimeSpan.FromSeconds(2);
    private static readonly TimeSpan CacheTime = TimeSpan.FromSeconds(30);

    internal WsOnlineRpcRegistry(TimeProvider? clock = null, Func<WsPluginRequest, bool>? allow = null,
        int loginLimit = 2048, int workLimit = 2048, int queueLimit = 256)
    {
        if (loginLimit < 1 || workLimit < 1 || queueLimit < 1) throw new ArgumentOutOfRangeException();
        _clock = clock ?? TimeProvider.System;
        _allow = allow ?? (q => q.Operation == 0); // First integration is query-only, never mutation by default.
        _loginLimit = loginLimit; _workLimit = workLimit; _queueLimit = queueLimit;
    }

    // Only the successful one-shot consume integration may call this, with the resolved user.
    // Not an HTTP registration endpoint. Never invoke with a client-asserted user or arbitrary hash.
    internal bool RecordConsumedLogin(string hash, WsGateOwner owner, string session, string user)
    {
        if (!Hash(hash) || !Owner(owner) || !Atom(session, 80) || !Atom(user, 32)) return false;
        lock (_sync)
        {
            Prune();
            if (_logins.Count >= _loginLimit || _logins.ContainsKey(hash)) return false;
            _logins.Add(hash, new(owner, session, user, _clock.GetUtcNow().AddHours(12)));
            return true;
        }
    }

    internal WsRoleBinding? Bind(string hash, WsGateOwner owner, string session, ulong epoch,
        long roleId, int actorId, ulong gsSession)
    {
        lock (_sync)
        {
            Prune();
            if (!_logins.TryGetValue(hash, out var login) || login.Terminal || login.Owner != owner
                || login.Session != session || epoch == 0 || roleId <= 0 || actorId <= 0 || gsSession == 0) return null;
            // An exact retry is idempotent, never a lease extension or implicit role switch.
            if (login.Binding is { } existing && epoch == existing.Epoch)
                return existing.RoleId == roleId && existing.ActorId == actorId && existing.GsSession == gsSession ? existing : null;
            if (epoch <= login.HighestEpoch) return null;
            Invalidate(login);
            login.HighestEpoch = epoch;
            var expires = Min(_clock.GetUtcNow() + LeaseTime, login.Expires);
            return login.Binding = new(Id(), epoch, session, roleId, actorId, gsSession, expires);
        }
    }

    internal WsRoleBinding? Renew(string hash, WsGateOwner owner, string leaseId, ulong epoch)
    {
        lock (_sync)
        {
            Prune();
            if (!Current(hash, owner, leaseId, epoch, out var login)) return null;
            return login.Binding = login.Binding! with { Expires = Min(_clock.GetUtcNow() + LeaseTime, login.Expires) };
        }
    }

    internal bool Revoke(string hash, WsGateOwner owner, string leaseId, ulong epoch, bool terminal)
    {
        lock (_sync)
        {
            Prune();
            if (!Current(hash, owner, leaseId, epoch, out var login)) return false;
            Invalidate(login); login.Terminal = terminal;
            return true;
        }
    }

    internal bool RevokeLogin(string hash, WsGateOwner owner, string session)
    {
        lock (_sync)
        {
            Prune();
            if (!_logins.TryGetValue(hash, out var login) || login.Owner != owner || login.Session != session) return false;
            Invalidate(login); login.Terminal = true; return true;
        }
    }

    // Realm is derived from the configured listener, never from an untrusted RPC body.
    internal WsRpcAdmission Submit(string realm, WsPluginRequest request)
    {
        lock (_sync)
        {
            Prune();
            if (!_logins.TryGetValue(request.TicketHash, out var login) || login.Owner.Realm != realm
                || login.Terminal || login.Binding is not { } binding)
                return Reject(request, 1);
            if (request.ClaimedActor != 0 && request.ClaimedActor != binding.ActorId) return Reject(request, 2);
            // A zero actor is useful for initial readonly snapshots, never for a mutation.
            if (request.Operation is not (0 or 100) && request.ClaimedActor == 0) return Reject(request, 2);
            if (!_allow(request)) return Reject(request, 4);
            var duplicate = _work.Values.FirstOrDefault(w => w.Value.Binding.LeaseId == binding.LeaseId && w.Value.Request.Sequence == request.Sequence);
            if (duplicate is not null)
                return duplicate.Value.Request.Fingerprint == request.Fingerprint
                    ? new(duplicate.Response is null ? (byte)255 : duplicate.Response[14], duplicate.Value.WorkId, duplicate.Response?.ToArray())
                    : Reject(request, 2);
            // Client uses random initial sequence then ++ under its lock. Keep watermark beyond cache TTL.
            if (request.Sequence <= login.HighestSequence) return Reject(request, 2);
            if (_clock.GetUtcNow() - login.LastAccepted < TimeSpan.FromMilliseconds(150)
                || _work.Count >= _workLimit || _queue.Count >= _queueLimit
                || _work.Values.Any(w => w.Value.Binding.LeaseId == binding.LeaseId && w.Response is null)) return Reject(request, 3);
            var job = new WsRpcWork(Id(), login.Owner, binding, request);
            _work.Add(job.WorkId, new(job, _clock.GetUtcNow())); _queue.Enqueue(job.WorkId);
            login.HighestSequence = request.Sequence; login.LastAccepted = _clock.GetUtcNow();
            return new(255, job.WorkId); // Internal pending, MUST NOT encode 255 on wire.
        }
    }

    internal IReadOnlyList<WsRpcWork> Poll(WsGateOwner owner, int maximum)
    {
        if (maximum is < 1 or > 32) throw new ArgumentOutOfRangeException(nameof(maximum));
        lock (_sync)
        {
            Prune();
            var result = new List<WsRpcWork>();
            // Inspect each original queue entry once; preserve other Gates' entries in order.
            int count = _queue.Count;
            while (count-- > 0 && result.Count < maximum)
            {
                var id = _queue.Dequeue();
                if (!_work.TryGetValue(id, out var work) || work.Response is not null) continue;
                if (work.Value.Owner != owner) { _queue.Enqueue(id); continue; }
                work.Delivered = true; result.Add(work.Value);
            }
            return result;
        }
    }

    internal bool Complete(WsGateOwner owner, string workId, string leaseId, ulong epoch, ulong sequence,
        byte status, string snapshot)
    {
        lock (_sync)
        {
            Prune();
            if (!_work.TryGetValue(workId, out var work) || !work.Delivered || work.Response is not null
                || work.Value.Owner != owner || work.Value.Binding.LeaseId != leaseId
                || work.Value.Binding.Epoch != epoch || work.Value.Request.Sequence != sequence
                || !Current(work.Value.Request.TicketHash, owner, leaseId, epoch, out _)) return false;
            var encoded = WsPluginRpcProtocol.Encode(work.Value.Request, status, work.Value.Binding.ActorId, snapshot);
            work.Response = encoded; work.Finished = _clock.GetUtcNow(); return true;
        }
    }

    private bool Current(string hash, WsGateOwner owner, string id, ulong epoch, out Login login)
    {
        if (_logins.TryGetValue(hash, out login!) && !login.Terminal && login.Owner == owner
            && login.Binding is { } b && b.LeaseId == id && b.Epoch == epoch) return true;
        login = null!; return false;
    }
    private void Invalidate(Login login)
    {
        if (login.Binding is { } binding)
            foreach (var work in _work.Values.Where(w => w.Value.Binding.LeaseId == binding.LeaseId))
            {
                // Also scrub completed success: revocation must precede any replay.
                work.Response = WsPluginRpcProtocol.Encode(work.Value.Request, 1, 0, "");
                work.Finished = _clock.GetUtcNow();
            }
        login.Binding = null;
    }
    private void Prune()
    {
        var now = _clock.GetUtcNow();
        foreach (var login in _logins.Values)
            if (login.Binding is { } b && b.Expires <= now) { Invalidate(login); login.Terminal = true; }
        foreach (var entry in _logins.Where(p => p.Value.Expires <= now).ToArray())
        { Invalidate(entry.Value); _logins.Remove(entry.Key); }
        foreach (var work in _work.Values)
            if (work.Response is null && now - work.Created >= WorkTime)
            { work.Response = WsPluginRpcProtocol.Encode(work.Value.Request, 4, 0, ""); work.Finished = now; }
        foreach (var entry in _work.Where(p => p.Value.Response is not null && now - p.Value.Finished >= CacheTime).ToArray())
            _work.Remove(entry.Key);
        // Compact stale queue entries to avoid revoked jobs exhausting the queue indefinitely.
        int count = _queue.Count;
        while (count-- > 0) { var id = _queue.Dequeue(); if (_work.TryGetValue(id, out var w) && w.Response is null) _queue.Enqueue(id); }
    }
    private static WsRpcAdmission Reject(WsPluginRequest q, byte status) => new(status, Response: WsPluginRpcProtocol.Encode(q, status, 0, ""));
    private static string Id() => Guid.NewGuid().ToString("N").ToUpperInvariant();
    private static DateTimeOffset Min(DateTimeOffset a, DateTimeOffset b) => a < b ? a : b;
    private static bool Hash(string s) => s.Length == 64 && s.All(c => c is >= '0' and <= '9' or >= 'A' and <= 'F');
    private static bool Atom(string s, int max) => s.Length >= 1 && s.Length <= max && s.All(c => c is >= '!' and <= '~');
    private static bool Owner(WsGateOwner o) => Atom(o.Realm, 80) && Atom(o.GateId, 32)
        && o.GateBoot.Length == 32 && o.GateBoot.All(c => c is >= '0' and <= '9' or >= 'A' and <= 'F');
}

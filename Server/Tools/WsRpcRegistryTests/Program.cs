using System.Buffers.Binary;
using System.Text;
using AccountServer.DeferredRpc;

var tests = 0;
void Check(bool condition, string name) { if (!condition) throw new Exception(name); tests++; Console.WriteLine("PASS " + name); }
void Bad(Action action, string name) { try { action(); } catch (Exception e) when (e is InvalidDataException or EncoderFallbackException) { Check(true, name); return; } throw new Exception(name); }
byte[] Frame(ulong seq = 1, byte op = 0, int item = 0, int actor = 7, string token = "0123456789ABCDEF0123456789ABCDEF", string legacy = "")
{
    byte[] t = Encoding.ASCII.GetBytes(token), ext = Convert.FromHexString(legacy);
    var b = new byte[24 + t.Length + (op == 100 ? 2 + ext.Length : 0)]; "CQYHW2"u8.CopyTo(b);
    BinaryPrimitives.WriteUInt64LittleEndian(b.AsSpan(6), seq); b[14] = op;
    BinaryPrimitives.WriteInt32LittleEndian(b.AsSpan(15), item); BinaryPrimitives.WriteInt32LittleEndian(b.AsSpan(19), actor);
    b[23] = (byte)t.Length; t.CopyTo(b, 24);
    if (op == 100) { BinaryPrimitives.WriteUInt16LittleEndian(b.AsSpan(24 + t.Length), (ushort)ext.Length); ext.CopyTo(b, 26 + t.Length); }
    return b;
}
WsPluginRequest Q(ulong seq = 1, byte op = 0, int item = 0, int actor = 7, string token = "0123456789ABCDEF0123456789ABCDEF", string legacy = "") => WsPluginRpcProtocol.Parse(Frame(seq, op, item, actor, token, legacy));
var q = Q();
Check(q.Sequence == 1 && q.Operation == 0 && q.TicketHash.Length == 64, "parse query and retain hash only");
foreach (var n in Enumerable.Range(0, 25)) Bad(() => WsPluginRpcProtocol.Parse(new byte[n]), "short frame " + n);
Bad(() => Q(0), "zero seq"); Bad(() => Q(actor: -1), "negative actor");
Bad(() => Q(op: 99), "unknown op"); Bad(() => Q(op: 1), "zero wing item");
Bad(() => Q(op: 1, item: 65536), "wing item overflow"); Bad(() => Q(op: 2, item: 1), "remove item must zero");
Bad(() => Q(item: 1), "query item must zero"); Bad(() => Q(token: ""), "empty ticket");
Bad(() => Q(token: new string('A', 81)), "ticket too long"); Bad(() => Q(token: "has space"), "ticket printable nonspace");
Bad(() => WsPluginRpcProtocol.Parse([.. Frame(), 0]), "trailing bytes");
foreach (var op in new byte[] { 1, 2, 3, 11, 12, 13 }) Check(Q(op: op, item: op is 2 or 12 ? 0 : 1).Operation == op, "known op " + op);
foreach (var entry in new[] { ("CQYHSP", 0), ("CQYHSS", 0), ("CQYHSL", 0), ("CQYHST", 0), ("CQYHVP", 0), ("CQYHVS", 0), ("CQYHDP", 0), ("CQYHAS", 0), ("CQYHFP", 0), ("CQYHFT", 3), ("CQYHSU", 2), ("CQYHSV", 2), ("CQYHVA", 1), ("CQYHAA", 1), ("CQYHDA", 1) })
{
    string hex = Convert.ToHexString(Encoding.ASCII.GetBytes(entry.Item1)) + new string('0', entry.Item2 * 2);
    Check(Q(op: 100, legacy: hex).LegacyHex == hex, "legacy grammar " + entry.Item1);
    Bad(() => Q(op: 100, legacy: hex + "00"), "legacy exact length " + entry.Item1);
}
Bad(() => Q(op: 100, legacy: Convert.ToHexString("CQYHXX"u8)), "unknown legacy");
var response = WsPluginRpcProtocol.Encode(q, 0, 7, "Clone.CfgDone\n");
Check(response.Length == 65 && response[14] == 0 && BinaryPrimitives.ReadInt32LittleEndian(response.AsSpan(15)) == 7, "response ABI");
Check(Convert.ToHexString(response.AsSpan(19, 32)) == q.TicketHash, "response exact ticket digest");
Check(BinaryPrimitives.ReadInt32LittleEndian(WsPluginRpcProtocol.Encode(q, 1, 99, "").AsSpan(15)) == 0, "failed response actor zero");
Bad(() => WsPluginRpcProtocol.Encode(q, 0, 0, "snapshot"), "success canonical actor required");
Bad(() => WsPluginRpcProtocol.Encode(q, 0, 7, ""), "success snapshot required");
Bad(() => WsPluginRpcProtocol.Encode(q, 5, 7, "snapshot"), "status bounded");
Bad(() => WsPluginRpcProtocol.Encode(q, 4, 0, "unsupported"), "failure must exactly 51 bytes without text");
Bad(() => WsPluginRpcProtocol.Encode(q, 0, 7, new string('a', 60001)), "snapshot byte bound");
Bad(() => WsPluginRpcProtocol.Encode(q, 0, 7, "\uD800"), "strict UTF8 surrogate rejection");
var owner = new WsGateOwner("realm1", "gate1", new string('A', 32));
var other = owner with { GateBoot = new string('B', 32) };
var clock = new FakeTime(); var registry = new WsOnlineRpcRegistry(clock);
Check(registry.Bind(q.TicketHash, owner, "s1", 1, 100, 7, 2) is null, "no arbitrary hash bind");
Check(registry.RecordConsumedLogin(q.TicketHash, owner, "s1", "testuser"), "trusted consumed fact accepted");
Check(!registry.RecordConsumedLogin(q.TicketHash, owner, "s1", "testuser"), "consumed fact cannot replay");
Check(registry.Bind(q.TicketHash, other, "s1", 1, 100, 7, 2) is null, "wrong GateBoot denied");
Check(registry.Bind(q.TicketHash, owner, "other", 1, 100, 7, 2) is null, "wrong session denied");
Check(registry.Bind(q.TicketHash, owner, "s1", 0, 100, 7, 2) is null, "epoch zero denied");
var binding = registry.Bind(q.TicketHash, owner, "s1", 1, 100, 7, 2)!;
Check(binding is not null, "canonical role bind");
Check(registry.Bind(q.TicketHash, owner, "s1", 1, 100, 7, 2) == binding, "bind retry idempotent");
Check(registry.Bind(q.TicketHash, owner, "s1", 1, 101, 7, 2) is null, "same epoch cannot change role");
Check(registry.Submit("realm2", q).Status == 1, "wrong listener realm denied");
Check(registry.Submit("realm1", Q(actor: 8)).Status == 2, "claimed actor mismatch denied");
Check(registry.Submit("realm1", Q(op: 1, item: 1)).Status == 4, "mutations disabled by default");
var admission = registry.Submit("realm1", q);
Check(admission.Status == 255 && admission.WorkId is not null, "query admitted pending only");
Check(registry.Submit("realm1", q).WorkId == admission.WorkId, "same request no reenqueuing");
Check(registry.Submit("realm1", Q(actor: 0)).Status == 2, "same seq different fingerprint denied");
Check(registry.Poll(other, 32).Count == 0, "other Gate cannot poll jobs");
var jobs = registry.Poll(owner, 32);
Check(jobs.Count == 1 && jobs[0].Binding.RoleId == 100 && jobs[0].Binding.ActorId == 7, "poll canonical role identity");
Check(registry.Poll(owner, 32).Count == 0, "jobs delivered once");
Check(!registry.Complete(other, admission.WorkId!, binding!.LeaseId, 1, 1, 0, "snapshot"), "wrong owner completion denied");
Check(!registry.Complete(owner, admission.WorkId!, binding.LeaseId, 2, 1, 0, "snapshot"), "wrong epoch completion denied");
Check(registry.Complete(owner, admission.WorkId!, binding.LeaseId, 1, 1, 0, "snapshot"), "real result completion");
var replay = registry.Submit("realm1", q); Check(replay.Status == 0 && replay.Response is not null, "completed retry from cache");
replay.Response![14] = 4; Check(registry.Submit("realm1", q).Status == 0, "response cache immutable to caller");
Check(!registry.Complete(owner, admission.WorkId!, binding.LeaseId, 1, 1, 0, "again"), "completion no replay");
clock.Advance(TimeSpan.FromMilliseconds(151));
Check(registry.Submit("realm1", Q(2)).Status == 255, "next sequence admitted");
Check(registry.Submit("realm1", Q(3)).Status == 3, "one pending per lease and throttle");
clock.Advance(TimeSpan.FromSeconds(3));
Check(registry.Submit("realm1", Q(2)).Status == 4, "timed out work reserved failure");
Check(registry.Poll(owner, 32).Count == 0, "timed out job never delivered");
clock.Advance(TimeSpan.FromSeconds(31));
Check(registry.Submit("realm1", Q(1)).Status == 2 && registry.Submit("realm1", Q(2)).Status == 2, "watermark outlives cache");
Check(registry.Renew(q.TicketHash, other, binding.LeaseId, 1) is null, "renew owner enforced");
Check(registry.Renew(q.TicketHash, owner, binding.LeaseId, 1) is not null, "live lease renew");
var active = registry.Submit("realm1", Q(3)); Check(active.Status == 255, "third sequence admitted");
var delivered = registry.Poll(owner, 1).Single();
Check(registry.Revoke(q.TicketHash, owner, binding.LeaseId, 1, false), "role leave revoke");
Check(registry.Submit("realm1", Q(3)).Status == 1, "revoke invalidates queued response");
Check(!registry.Complete(owner, delivered.WorkId, binding.LeaseId, 1, 3, 0, "old role snapshot"), "late result after revoke denied");
Check(registry.Bind(q.TicketHash, owner, "s1", 1, 100, 7, 2) is null, "old role epoch cannot revive");
var next = registry.Bind(q.TicketHash, owner, "s1", 2, 101, 8, 3)!;
Check(next is not null && next.LeaseId != binding.LeaseId, "role switch fresh epoch lease");
Check(registry.Submit("realm1", Q(4)).Status == 2, "old actor after switch denied");
Check(registry.Renew(q.TicketHash, owner, binding.LeaseId, 1) is null, "old lease renew denied");
Check(registry.Revoke(q.TicketHash, owner, next!.LeaseId, 2, true), "disconnect terminal revoke");
Check(registry.Bind(q.TicketHash, owner, "s1", 3, 102, 9, 4) is null, "terminal login cannot revive");
var expClock = new FakeTime(); var exp = new WsOnlineRpcRegistry(expClock);
exp.RecordConsumedLogin(q.TicketHash, owner, "s", "testuser"); var expBind = exp.Bind(q.TicketHash, owner, "s", 1, 1, 7, 2)!;
expClock.Advance(TimeSpan.FromSeconds(45));
Check(exp.Submit("realm1", q).Status == 1 && exp.Renew(q.TicketHash, owner, expBind.LeaseId, 1) is null, "lease expires and fails closed");
Check(exp.Bind(q.TicketHash, owner, "s", 2, 1, 7, 2) is null, "expiry requires new login");
var bounded = new WsOnlineRpcRegistry(new FakeTime(), loginLimit: 1, workLimit: 1, queueLimit: 1);
Check(bounded.RecordConsumedLogin(q.TicketHash, owner, "s", "u"), "capacity first fact");
Check(!bounded.RecordConsumedLogin(Q(token: "other").TicketHash, owner, "s2", "u2"), "fact capacity bounded");
bounded.Bind(q.TicketHash, owner, "s", 1, 1, 7, 2);
var concurrent = await Task.WhenAll(Enumerable.Range(0, 32).Select(_ => Task.Run(() => bounded.Submit("realm1", q))));
Check(concurrent.Select(a => a.WorkId).Distinct().Count() == 1 && bounded.Poll(owner, 32).Count == 1, "concurrent duplicates execute once");
var caps = new WsOnlineRpcRegistry(new FakeTime(), loginLimit: 4, workLimit: 1, queueLimit: 1);
caps.RecordConsumedLogin(q.TicketHash, owner, "s", "u"); caps.Bind(q.TicketHash, owner, "s", 1, 1, 7, 2);
var qOther = Q(token: "other"); caps.RecordConsumedLogin(qOther.TicketHash, owner, "s2", "u2");
caps.Bind(qOther.TicketHash, owner, "s2", 1, 2, 7, 3);
Check(caps.Submit("realm1", q).Status == 255 && caps.Submit("realm1", qOther).Status == 3, "global work and queue limits");
Check(caps.RevokeLogin(q.TicketHash, owner, "s"), "whole login revoke");
Check(caps.Submit("realm1", q).Status == 1 && !caps.RevokeLogin(qOther.TicketHash, other, "s2"), "whole login revoke owner scope");
var beforeBind = new WsOnlineRpcRegistry(); beforeBind.RecordConsumedLogin(q.TicketHash, owner, "s", "u");
Check(beforeBind.RevokeLogin(q.TicketHash, owner, "s") && beforeBind.Bind(q.TicketHash, owner, "s", 1, 1, 7, 2) is null, "disconnect before role selection terminal");
var expireFactClock = new FakeTime(); var expireFact = new WsOnlineRpcRegistry(expireFactClock);
expireFact.RecordConsumedLogin(q.TicketHash, owner, "s", "u"); expireFactClock.Advance(TimeSpan.FromHours(12));
Check(expireFact.Bind(q.TicketHash, owner, "s", 1, 1, 7, 2) is null, "unbound consumed fact bounded lifetime");
var mutation = new WsOnlineRpcRegistry(allow: WsPluginRpcProtocol.AppearanceOnly);
mutation.RecordConsumedLogin(q.TicketHash, owner, "s", "u"); mutation.Bind(q.TicketHash, owner, "s", 1, 1, 7, 2);
Check(mutation.Submit("realm1", Q(op: 1, item: 1, actor: 0)).Status == 2, "optional mutation still requires canonical actor");
Check(!WsPluginRpcProtocol.AppearanceOnly(Q(op: 100, legacy: Convert.ToHexString("CQYHSP"u8))), "unimplemented named module policy denied");
Console.WriteLine($"TOTAL {tests} passed; no sockets opened, no runtime changed");

sealed class FakeTime : TimeProvider
{
    private DateTimeOffset _now = DateTimeOffset.FromUnixTimeSeconds(1700000000);
    public override DateTimeOffset GetUtcNow() => _now;
    internal void Advance(TimeSpan elapsed) => _now += elapsed;
}

using System.Buffers.Binary;
using System.Security.Cryptography;
using System.Text;

namespace AccountServer.DeferredRpc;

// Deliberately unconnected to listeners. Parsing never retains the bearer ticket.
internal sealed record WsPluginRequest(ulong Sequence, byte Operation, int Item, int ClaimedActor,
    string TicketHash, string Fingerprint, string LegacyHex);

internal static class WsPluginRpcProtocol
{
    internal static readonly UTF8Encoding StrictUtf8 = new(false, true);

    internal static WsPluginRequest Parse(ReadOnlySpan<byte> data)
    {
        if (data.Length is < 25 or > 176 || !data[..6].SequenceEqual("CQYHW2"u8)) Bad();
        var seq = BinaryPrimitives.ReadUInt64LittleEndian(data[6..]);
        byte op = data[14], n = data[23];
        int item = BinaryPrimitives.ReadInt32LittleEndian(data[15..]);
        int actor = BinaryPrimitives.ReadInt32LittleEndian(data[19..]);
        if (seq == 0 || actor < 0 || n is < 1 or > 80 || 24 + n > data.Length
            || op is not (0 or 1 or 2 or 3 or 11 or 12 or 13 or 100)) Bad();
        foreach (byte b in data.Slice(24, n)) if (b is < 33 or > 126) Bad();
        if ((op is 0 or 2 or 12 or 100) ? item != 0 : item <= 0) Bad();
        if (op is 1 or 3 && item > ushort.MaxValue) Bad();
        int end = 24 + n;
        string legacy = "";
        if (op == 100)
        {
            if (end + 2 > data.Length) Bad();
            int length = BinaryPrimitives.ReadUInt16LittleEndian(data[end..]);
            end += 2;
            if (length is < 6 or > 70 || end + length != data.Length) Bad();
            var extension = data.Slice(end, length);
            int extra = Encoding.ASCII.GetString(extension[..6]) switch
            {
                "CQYHSP" or "CQYHSS" or "CQYHSL" or "CQYHST" or "CQYHVP" or "CQYHVS"
                    or "CQYHDP" or "CQYHAS" or "CQYHFP" => 0,
                "CQYHFT" => 3,
                "CQYHSU" or "CQYHSV" => 2,
                "CQYHVA" or "CQYHAA" or "CQYHDA" => 1,
                _ => -1
            };
            if (extra < 0 || length != 6 + extra) Bad();
            legacy = Convert.ToHexString(extension);
        }
        else if (end != data.Length) Bad();
        return new(seq, op, item, actor, Convert.ToHexString(SHA256.HashData(data.Slice(24, n))),
            Convert.ToHexString(SHA256.HashData(data)), legacy);
    }

    internal static bool AppearanceOnly(WsPluginRequest q) => q.Operation != 100
        || q.LegacyHex.StartsWith("435159484650", StringComparison.Ordinal) // CQYHFP
        || q.LegacyHex.StartsWith("435159484654", StringComparison.Ordinal); // CQYHFT

    internal static byte[] Encode(WsPluginRequest q, byte status, int actor, string text)
    {
        if (status > 4 || status == 0 && (actor <= 0 || string.IsNullOrEmpty(text))
            || status != 0 && text.Length != 0) Bad();
        byte[] utf8 = StrictUtf8.GetBytes(text);
        if (utf8.Length > 60000 || q.TicketHash.Length != 64) Bad();
        var payload = new byte[51 + utf8.Length];
        "CQYHR2"u8.CopyTo(payload);
        BinaryPrimitives.WriteUInt64LittleEndian(payload.AsSpan(6), q.Sequence);
        payload[14] = status;
        BinaryPrimitives.WriteInt32LittleEndian(payload.AsSpan(15), status == 0 ? actor : 0);
        Convert.FromHexString(q.TicketHash).CopyTo(payload, 19);
        utf8.CopyTo(payload, 51);
        return payload;
    }

    private static void Bad() => throw new InvalidDataException("Invalid plugin RPC frame");
}

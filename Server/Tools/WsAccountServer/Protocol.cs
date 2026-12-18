using System.Buffers.Binary;
using System.Text;

namespace AccountServer;

public static class Protocol
{
    public const ushort Login = 1280;
    public const ushort LoginFail = 1281;
    public const ushort Register = 1282;
    public const ushort RegisterFail = 1283;
    public const ushort Ticket = 1286;
    public const ushort TicketFail = 1287;
    public const ushort Kick = 1288;
    public const ushort ErrorCode = 1291;
    public const ushort KeepAlive = 1296;

    public static byte[] EncodeText(ushort id, string text)
    {
        var body = Encoding.UTF8.GetBytes(text ?? "");
        if (body.Length > 65531)
            throw new ArgumentException("协议内容过长。");
        var packet = new byte[body.Length + 4];
        BinaryPrimitives.WriteUInt16LittleEndian(packet, id);
        BinaryPrimitives.WriteUInt16LittleEndian(packet.AsSpan(2), (ushort)packet.Length);
        body.CopyTo(packet, 4);
        return packet;
    }

    public static byte[] EncodeFixed(ushort id, ReadOnlySpan<byte> payload = default)
    {
        var packet = new byte[2 + payload.Length];
        BinaryPrimitives.WriteUInt16LittleEndian(packet, id);
        payload.CopyTo(packet.AsSpan(2));
        return packet;
    }

    public static async Task<(ushort Id, byte[] Payload)> ReadAsync(Stream stream, CancellationToken ct)
    {
        var idBuf = new byte[2];
        await stream.ReadExactlyAsync(idBuf, ct).ConfigureAwait(false);
        var id = BinaryPrimitives.ReadUInt16LittleEndian(idBuf);

        // 注意：1282 注册成功应答是固定 2 字节（EncodeFixed），但客户端发来的注册请求是长度前缀+正文。
        // 本进程只读客户端请求，因此 1282 按变长包解析。
        int fixedTotal = id switch
        {
            1284 or 1289 or 1290 or 1298 => 2,
            ErrorCode => 6,
            KeepAlive => 2,
            _ => 0
        };

        if (id == KeepAlive)
            return (id, Array.Empty<byte>());

        if (fixedTotal != 0)
        {
            var payload = new byte[fixedTotal - 2];
            if (payload.Length > 0)
                await stream.ReadExactlyAsync(payload, ct).ConfigureAwait(false);
            return (id, payload);
        }

        var lenBuf = new byte[2];
        await stream.ReadExactlyAsync(lenBuf, ct).ConfigureAwait(false);
        var totalLen = BinaryPrimitives.ReadUInt16LittleEndian(lenBuf);
        if (totalLen < 4)
            throw new InvalidDataException($"包长度无效：{totalLen}");
        var body = new byte[totalLen - 4];
        if (body.Length > 0)
            await stream.ReadExactlyAsync(body, ct).ConfigureAwait(false);
        return (id, body);
    }

    public static string PayloadText(byte[] payload)
    {
        var end = payload.Length;
        while (end > 0 && payload[end - 1] == 0)
            end--;
        return Encoding.UTF8.GetString(payload, 0, end).Trim();
    }
}

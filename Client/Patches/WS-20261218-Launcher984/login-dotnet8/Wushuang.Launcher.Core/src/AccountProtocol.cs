using System.Buffers.Binary;
using System.Text;

namespace Wushuang.Launcher.Core;

public static class AccountProtocol
{
    public const ushort Login = 1280;
    public const ushort Ticket = 1286;
    public const ushort KeepAlive = 1296;

    public static byte[] Encode(ushort id, string text)
    {
        var body = Encoding.UTF8.GetBytes(text);
        if (body.Length > 65531)
            throw new ArgumentException("协议内容过长。");

        var packet = new byte[body.Length + 4];
        BinaryPrimitives.WriteUInt16LittleEndian(packet, id);
        BinaryPrimitives.WriteUInt16LittleEndian(packet.AsSpan(2), (ushort)packet.Length);
        body.CopyTo(packet, 4);
        return packet;
    }

    public static async Task<AccountPacket> ReadAsync(Stream stream, CancellationToken ct)
    {
        var idBuf = new byte[2];
        await stream.ReadExactlyAsync(idBuf, ct).ConfigureAwait(false);
        var id = BinaryPrimitives.ReadUInt16LittleEndian(idBuf);

        int fixedTotal = id switch
        {
            1282 or 1284 or 1289 or 1290 or 1298 => 2,
            1291 => 6,
            1280 or 1281 or 1283 or 1285 or 1286 or 1287 or 1288 or 1292 or 1293 or 1294 or 1295 => 0,
            _ => throw new InvalidDataException($"账号服务器返回未知消息：{id}。")
        };

        if (fixedTotal != 0)
        {
            var payload = new byte[fixedTotal - 2];
            if (payload.Length > 0)
                await stream.ReadExactlyAsync(payload, ct).ConfigureAwait(false);
            return new AccountPacket(id, payload);
        }

        var lenBuf = new byte[2];
        await stream.ReadExactlyAsync(lenBuf, ct).ConfigureAwait(false);
        var totalLen = BinaryPrimitives.ReadUInt16LittleEndian(lenBuf);
        if (totalLen < 4)
            throw new InvalidDataException($"账号服务器包长度无效：{totalLen}。");

        var body = new byte[totalLen - 4];
        if (body.Length > 0)
            await stream.ReadExactlyAsync(body, ct).ConfigureAwait(false);
        return new AccountPacket(id, body);
    }
}

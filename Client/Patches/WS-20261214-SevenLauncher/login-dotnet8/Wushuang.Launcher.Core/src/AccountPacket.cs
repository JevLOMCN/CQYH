using System.Text;

namespace Wushuang.Launcher.Core;

public sealed class AccountPacket(ushort id, byte[] payload)
{
    public ushort Id { get; } = id;
    public byte[] Payload { get; } = payload;

    /// <summary>UTF-8 文本；去掉协议里常见的尾随 \0 与空白。</summary>
    public string Text
    {
        get
        {
            var end = Payload.Length;
            while (end > 0 && Payload[end - 1] == 0)
                end--;
            return Encoding.UTF8.GetString(Payload, 0, end).Trim();
        }
    }
}

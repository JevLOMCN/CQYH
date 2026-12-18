using System.Buffers.Binary;

// Full authenticated state from this server only. The existing signed12
// transport binds it to the actual selected role and selection generation.
// This avoids guessing the protected vendor 743/744 message encryption.
static class CanonicalEliteEnvelope
{
    public static bool TryEncode(ReadOnlySpan<byte> source, uint role, ulong epoch, out byte[] result)
    {
        result = [];
        if (source.Length < 6 || BinaryPrimitives.ReadUInt16LittleEndian(source) != 907) return false;
        ushort op = BinaryPrimitives.ReadUInt16LittleEndian(source[4..]);
        if (op is not (389 or 743 or 744)) return false;
        if (role == 0 || role >= 0x10000000 || epoch == 0 ||
            !SwvenAppearanceCodec.TryDown(source, out var frame) || frame is null)
            throw new InvalidDataException("Elite/feature selected session boundary");
        // The 389 frame is an ordinary native 6-byte frame, unlike canonical
        // elite rows. Drop only its verified opcode, keeping its actual flag.
        ReadOnlySpan<byte> body = op == 389 ? frame.Payload.AsSpan(2) : frame.Payload;
        result = new byte[24 + body.Length];
        "OWNELIT1"u8.CopyTo(result);
        BinaryPrimitives.WriteUInt16LittleEndian(result.AsSpan(8), op);
        BinaryPrimitives.WriteUInt16LittleEndian(result.AsSpan(10), checked((ushort)body.Length));
        BinaryPrimitives.WriteUInt32LittleEndian(result.AsSpan(12), role);
        BinaryPrimitives.WriteUInt64LittleEndian(result.AsSpan(16), epoch);
        body.CopyTo(result.AsSpan(24));
        return true;
    }
}

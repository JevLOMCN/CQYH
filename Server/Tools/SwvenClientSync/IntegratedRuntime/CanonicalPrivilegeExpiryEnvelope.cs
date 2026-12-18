using System.Buffers.Binary;
static class CanonicalPrivilegeExpiryEnvelope
{
    public static bool Valid(ReadOnlySpan<byte> b, uint role)
    {
        if (b.Length != 24 || role == 0 || role >= 0x10000000 || BinaryPrimitives.ReadUInt32LittleEndian(b) != role) return false;
        uint now = BinaryPrimitives.ReadUInt32LittleEndian(b[4..]), start = BinaryPrimitives.ReadUInt32LittleEndian(b[12..]),
             expiry = BinaryPrimitives.ReadUInt32LittleEndian(b[16..]), previous = BinaryPrimitives.ReadUInt32LittleEndian(b[20..]);
        return now is > 0 and <= int.MaxValue && start <= int.MaxValue && expiry <= int.MaxValue && previous <= int.MaxValue &&
               b[9] == 0 && b[10] == 0 && b[11] == 0 &&
               (b[8] == 0 ? start == 0 && expiry == 0 : b[8] == 7 && start > 0 && start <= now && expiry > now && expiry > start);
    }
    public static bool TryEncode(ReadOnlySpan<byte> source, uint role, ulong epoch, out byte[] result)
    {
        result = [];
        if (source.Length < 6 || BinaryPrimitives.ReadUInt16LittleEndian(source) != 907 || BinaryPrimitives.ReadUInt16LittleEndian(source[4..]) != 752) return false;
        if (source.Length != 30 || BinaryPrimitives.ReadUInt16LittleEndian(source[2..]) != 30 || epoch == 0 || !Valid(source[6..], role))
            throw new InvalidDataException("Privilege expiry authoritative selected-session boundary");
        result = new byte[48]; "OWNPRIV1"u8.CopyTo(result);
        BinaryPrimitives.WriteUInt16LittleEndian(result.AsSpan(8), 752);
        BinaryPrimitives.WriteUInt16LittleEndian(result.AsSpan(10), 24);
        BinaryPrimitives.WriteUInt32LittleEndian(result.AsSpan(12), role);
        BinaryPrimitives.WriteUInt64LittleEndian(result.AsSpan(16), epoch);
        source[6..].CopyTo(result.AsSpan(24));return true;
    }
}

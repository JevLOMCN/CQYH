using System;
using System.Buffers.Binary;
using System.Text;

namespace SwvenClientSync.Candidate;

// Self-created NEW diagnostic roles only. Not a general production serializer.
// Input is the existing C++ WS packet AFTER transport XOR has been removed.
// Output is only the observed new clear payload, without header/XOR/RSA.
public static class BoundedRoleCodec
{
    private static readonly UTF8Encoding StrictUtf8 = new(false, true);
    private static readonly int[] NamePositions = { 45, 47, 91, 68, 48, 109, 56 };
    private static readonly int[] SavePositions = { 111, 84, 94, 92 };
    private static readonly int[] DeletePositions = { 72, 132, 119, 117 };

    public static bool TryEncodeList(ReadOnlySpan<byte> packet, out byte[] payload, out string error, bool allowExperimentalZeroPrefix = false)
    {
        payload = Array.Empty<byte>(); error = "";
        if (packet.Length != 849 || BinaryPrimitives.ReadUInt16LittleEndian(packet) != 1004)
            return Fail("Expected decoded WS opcode 1004, exactly 849 bytes.", out error);
        int count = packet[2];
        if (count > 9) return Fail("Role count exceeds nine.", out error);
        if (count != 0 && !allowExperimentalZeroPrefix)
            return Fail("Nonempty diagnostic encoding is gated: eight-byte prefix semantics are unproved; explicit experimental opt-in required.", out error);
        var result = new byte[1359]; result[0] = (byte)count;
        for (int i = 0; i < count; i++)
            if (!EncodeRole(packet.Slice(3 + i * 94, 94), result.AsSpan(9 + i * 150, 150), out error, false))
                return false;
        // Zero prefix is an unproved diagnostic hypothesis, NOT a known neutral
        // wire value. Nonempty encoding requires the explicit opt-in above.
        // Empty-list output retains only the previously disclosed experiment.
        payload = result; return true;
    }

    public static bool TryEncodeCreateAck(ReadOnlySpan<byte> packet, out byte[] payload, out string error, bool allowExperimentalZeroPrefix = false)
    {
        payload = Array.Empty<byte>(); error = "";
        if (packet.Length != 96 || BinaryPrimitives.ReadUInt16LittleEndian(packet) != 1005)
            return Fail("Expected decoded WS opcode 1005, exactly 96 bytes.", out error);
        if (!allowExperimentalZeroPrefix)
            return Fail("Create acknowledgement is gated: eight-byte prefix semantics are unproved; explicit experimental opt-in required.", out error);
        var result = new byte[158];
        if (!EncodeRole(packet.Slice(2, 94), result.AsSpan(8, 150), out error, true)) return false;
        payload = result; return true;
    }

    private static bool Fail(string reason, out string error) { error = reason; return false; }
    private static uint U32(ReadOnlySpan<byte> role, int offset) => BinaryPrimitives.ReadUInt32LittleEndian(role.Slice(offset, 4));
    private static bool EncodeRole(ReadOnlySpan<byte> source, Span<byte> destination, out string error, bool creationAck)
    {
        error = "";
        uint id = U32(source, 0), scene = U32(source, 68);
        if (id == 0 || id >= 65536) return Fail("Diagnostic role ID must be 1..65535; upper-byte mapping is unknown.", out error);
        int nameLength = source.Slice(4, 32).IndexOf((byte)0);
        if (nameLength < 1 || nameLength > 7) return Fail("Diagnostic name must be NUL-terminated UTF-8 with 1..7 bytes.", out error);
        try { StrictUtf8.GetCharCount(source.Slice(4, nameLength)); }
        catch (DecoderFallbackException) { return Fail("Role name is not valid UTF-8.", out error); }
        if (source[61] > 6 || source[62] < 1 || source[62] > 2 || (!creationAck && source[67] == 0))
            return Fail($"Invalid career/sex/list level: career={source[61]} sex={source[62]} level={source[67]}.", out error);
        if (scene >= 256) return Fail("Scene template must be below 256; upper-byte mapping is unknown.", out error);
        if (source[66] != 0 || source[72] != 0) return Fail("Nonzero skinColor/refineFx are not mapped.", out error);
        for (int i = 36; i <= 60; i++)
            if (source[i] != 0) return Fail("Guild/name-gap data is unsupported for new diagnostic roles.", out error);
        if (source[93] != 0) return Fail("Nonzero reserved role byte is unsupported.", out error);
        uint avatar0 = U32(source, 73), avatar1 = U32(source, 77), avatar2 = U32(source, 81);
        if ((avatar0 >> 24) != (avatar1 >> 24))
            return Fail("Avatar0/1 high bytes differ; ambiguous positions 40/62 cannot be chosen.", out error);
        if (avatar2 > 100) return Fail("Avatar2 must be <=100 (observed client normalization to absent appearance).", out error);

        destination[61] = (byte)id; destination[87] = (byte)(id >> 8);
        source.Slice(4, nameLength).CopyToMapped(destination, NamePositions);
        destination[90] = source[61]; destination[71] = source[62];
        destination[7] = source[63]; destination[81] = source[64]; destination[13] = source[65];
        destination[39] = source[67]; destination[21] = (byte)scene;
        source.Slice(85, 4).CopyToMapped(destination, SavePositions);
        source.Slice(89, 4).CopyToMapped(destination, DeletePositions);
        destination[133] = (byte)avatar0; destination[128] = (byte)(avatar0 >> 8); destination[59] = (byte)(avatar0 >> 16);
        destination[86] = (byte)avatar1; destination[10] = (byte)(avatar1 >> 8); destination[51] = (byte)(avatar1 >> 16);
        destination[40] = destination[62] = (byte)(avatar0 >> 24);
        // All unknown high ID/scene bytes, name tail, Avatar2, wings and show
        // fields remain zero. Avatar2<=100 is normalized to -1 by observed code.
        return true;
    }

    private static void CopyToMapped(this ReadOnlySpan<byte> source, Span<byte> destination, int[] positions)
    {
        for (int i = 0; i < source.Length; i++) destination[positions[i]] = source[i];
    }
}

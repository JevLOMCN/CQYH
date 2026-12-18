using System.Buffers.Binary;

// The old realm persists its elephant as 55. The current stock client used
// the same number for Roadster, so the bundled legacy model uses a free ID.
static class SwvenMountProjection
{
    internal const ushort ProfileRequest = 909;
    const byte ServerElephant = 55;
    const byte ClientElephant = 57;

    internal static bool IsClientMount(ushort id) => id == 0 ||
        (id is >= 1 and <= 54 && id != 17) || id is 56 or 57 or 100 or 101 or 102;

    internal static byte ToClient(byte id) => id == ServerElephant ? ClientElephant : id;
    internal static byte ToServer(byte id) => id == ClientElephant ? ServerElephant : id;
    static ushort ToClientWord(ushort id) => id == ServerElephant ? ClientElephant : id;

    internal static byte[] Snapshot(ReadOnlySpan<byte> wire, bool sixSlots)
    {
        const int clientPrefix = 16;
        int wirePrefix = sixSlots ? clientPrefix : 14;
        if (wire.Length < wirePrefix || (wire.Length - wirePrefix) % 2 != 0 ||
            wire.Length > wirePrefix + 255 * 2 || BinaryPrimitives.ReadUInt16LittleEndian(wire[2..]) != wire.Length)
            throw new InvalidDataException("Mount snapshot boundary");

        byte[] native = new byte[checked(wire.Length + clientPrefix - wirePrefix)];
        BinaryPrimitives.WriteUInt16LittleEndian(native, 29);
        BinaryPrimitives.WriteUInt16LittleEndian(native.AsSpan(2), checked((ushort)native.Length));
        for (int at = 4; at < wirePrefix; at += 2)
            BinaryPrimitives.WriteUInt16LittleEndian(native.AsSpan(at),ToClientWord(BinaryPrimitives.ReadUInt16LittleEndian(wire[at..])));
        for (int at = wirePrefix; at < wire.Length; at += 2)
        {
            ushort id = BinaryPrimitives.ReadUInt16LittleEndian(wire[at..]);
            if (id is 0 or > byte.MaxValue) throw new InvalidDataException("Invalid owned mount ID");
            BinaryPrimitives.WriteUInt16LittleEndian(native.AsSpan(at + clientPrefix - wirePrefix),ToClientWord(id));
        }
        return native;
    }
}

using System.Buffers.Binary;
using System.Text;

// Shipping CE0F20 reads the roster at 0x1f1c, and BBB300 advances 56 bytes per
// member. The legacy Gate snapshot has the same fixed prefix and 52-byte rows.
static class SwvenGuildSceneCodec
{
    const int Roster = 0x1f1c, OldMember = 52, CurrentMember = 56;
    static readonly UTF8Encoding TextEncoding = new(false, true);

    static ushort U16(ReadOnlySpan<byte> data, int offset) => BinaryPrimitives.ReadUInt16LittleEndian(data[offset..]);
    static uint U32(ReadOnlySpan<byte> data, int offset) => BinaryPrimitives.ReadUInt32LittleEndian(data[offset..]);
    static bool Guild(uint id) => (id & 0xf0000000u) == 0x60000000u;
    static bool Role(uint id) => id is > 0 and < 0x10000000u;
    static void Need(bool valid, string problem)
    {
        if (!valid) throw new InvalidDataException(problem);
    }

    static void Text(ReadOnlySpan<byte> value, bool allowEmpty = false)
    {
        int end = value.IndexOf((byte)0);
        Need(end >= (allowEmpty ? 0 : 1), "Guild text is not terminated");
        _ = TextEncoding.GetCharCount(value[..end]);
    }

    internal static byte[] RosterForClient(ReadOnlySpan<byte> source, uint ownRole, out uint guild)
    {
        Need(source.Length >= Roster && U16(source, 0) == 588 && U16(source, 2) == source.Length,
            "Guild snapshot framing");
        int count = source[34];
        guild = U32(source, 4);
        Need(Guild(guild) && Role(ownRole) && count > 0 && source.Length == Roster + count * OldMember,
            "Guild snapshot identity and member count");
        Text(source.Slice(8, 25));
        Text(source.Slice(47, 32));
        Text(source.Slice(79, 32), true);
        Text(source.Slice(111, 101), true);
        // These are the native bounded fixed-list readers in CE0F20.
        Need(source[0x14e] <= 10 && source[0x221] <= 10 && source[0x63c] <= 10 && source[0x7a5] <= 64,
            "Guild snapshot fixed-list counters");

        byte[] result = new byte[Roster + count * CurrentMember];
        source[..Roster].CopyTo(result);
        BinaryPrimitives.WriteUInt16LittleEndian(result.AsSpan(2), checked((ushort)result.Length));
        bool ownMember = false;
        var ids = new HashSet<uint>();
        for (int index = 0; index < count; index++)
        {
            var row = source.Slice(Roster + index * OldMember, OldMember);
            uint role = U32(row, 0);
            Need(Role(role) && ids.Add(role) && row[38] <= 6, "Guild member identity or career");
            Text(row.Slice(4, 32));
            ownMember |= role == ownRole;
            row.CopyTo(result.AsSpan(Roster + index * CurrentMember));
        }
        Need(ownMember, "Guild snapshot does not include the selected role");
        return result;
    }

    internal static byte[] ActorForClient(uint role, uint guild)
    {
        Need(Role(role) && (guild == 0 || Guild(guild)), "Guild actor identity");
        var frame = new byte[10];
        BinaryPrimitives.WriteUInt16LittleEndian(frame, 226);
        BinaryPrimitives.WriteUInt32LittleEndian(frame.AsSpan(2), role);
        BinaryPrimitives.WriteUInt32LittleEndian(frame.AsSpan(6), guild);
        return frame;
    }

    internal static byte[] ActorForClient(ReadOnlySpan<byte> source)
    {
        Need(source.Length == 10 && U16(source, 0) == 223, "Guild actor boundary");
        return ActorForClient(U32(source, 2), U32(source, 6));
    }
}

// One downstream selection can receive its authoritative membership before
// the native owner actor is created. Keep the latest update within that epoch.
sealed class SwvenGuildSceneState
{
    uint role;
    uint? guild;
    byte[]? pendingRoster;
    bool arrived;

    internal void Select(uint roleId)
    {
        role = roleId;
        guild = null;
        pendingRoster = null;
        arrived = false;
    }

    internal void LeaveScene() => arrived = false;

    internal byte[][] Arrive()
    {
        arrived = true;
        byte[]? roster = pendingRoster;
        pendingRoster = null;
        if (!guild.HasValue) return [];
        byte[] actor = SwvenGuildSceneCodec.ActorForClient(role, guild.Value);
        return roster is null ? [actor] : [roster, actor];
    }

    internal byte[][] Roster(ReadOnlySpan<byte> source)
    {
        byte[] roster = SwvenGuildSceneCodec.RosterForClient(source, role, out uint currentGuild);
        guild = currentGuild;
        if (arrived) return [roster, SwvenGuildSceneCodec.ActorForClient(role, currentGuild)];
        pendingRoster = roster;
        return [];
    }

    internal byte[][] Actor(ReadOnlySpan<byte> source)
    {
        byte[] actor = SwvenGuildSceneCodec.ActorForClient(source);
        if (BinaryPrimitives.ReadUInt32LittleEndian(actor.AsSpan(2)) != role) return [actor];
        uint currentGuild = BinaryPrimitives.ReadUInt32LittleEndian(actor.AsSpan(6));
        if (guild != currentGuild) pendingRoster = null;
        guild = currentGuild;
        return arrived ? [actor] : [];
    }

    internal byte[][] LeaveGuild()
    {
        pendingRoster = null;
        guild = 0;
        return arrived ? [SwvenGuildSceneCodec.ActorForClient(role, 0)] : [];
    }
}

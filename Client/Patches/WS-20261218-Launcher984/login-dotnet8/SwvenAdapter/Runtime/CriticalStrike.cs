using System.Buffers.Binary;

internal static class CriticalStrike
{
    // Client opcode 98 is a mapped WS 97. Cast previews also contain flags, but no settled damage.
    internal static bool TryRead(ReadOnlySpan<byte> frame,uint own,out uint target,out int amount)
    {
        target=0; amount=0;
        if(frame.Length!=28 || BinaryPrimitives.ReadUInt16LittleEndian(frame)!=98 ||
           own==0 || own>>28!=0 || BinaryPrimitives.ReadUInt32LittleEndian(frame[2..])!=own) return false;

        const ushort crit=1, dodge=4, miss=16, immune=64;
        ushort flags=BinaryPrimitives.ReadUInt16LittleEndian(frame[25..]);
        if((flags & (crit|dodge|miss|immune))!=crit)return false;
        uint id=BinaryPrimitives.ReadUInt32LittleEndian(frame[13..]);
        int delta=BinaryPrimitives.ReadInt32LittleEndian(frame[17..]);
        if(id==0 || id==own || id>>28>1 || delta>=0 || delta==int.MinValue)return false;
        target=id;
        amount=-delta;
        return true;
    }
}


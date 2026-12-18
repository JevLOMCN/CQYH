using System.Buffers.Binary;

// Legacy WS and current Shipping disagree on the critical-hit bit only.
// Apply the same conversion to cast targets and resolved damage, for every
// real caster (role, battle soul and phantom) without changing combat state.
static class SwvenCombatCodec
{
    internal static ushort HitFlags(ushort source)
    {
        if ((source & ~0x05fe) != 0) throw new InvalidDataException("Legacy combat flags");
        return (ushort)((source & ~0x0400) | ((source & 0x0400) != 0 ? 1 : 0));
    }
    static ushort U16(ReadOnlySpan<byte> b,int at=0)=>BinaryPrimitives.ReadUInt16LittleEndian(b[at..]);
    static void P16(byte[] b,int at,ushort value)=>BinaryPrimitives.WriteUInt16LittleEndian(b.AsSpan(at),value);
    public static bool TryDown(ReadOnlySpan<byte> b,out byte[] result,out string reason)
    {
        result=[];reason="not combat";
        if(b.Length<2)return false;
        ushort op=U16(b);
        if(op==52)
        {
            if(b.Length!=13 || BinaryPrimitives.ReadUInt32LittleEndian(b[2..])==0 || b[6]>1)
                throw new InvalidDataException("Freeze state boundary");
            result=b.ToArray();P16(result,0,53);reason="authoritative freeze state";return true;
        }
        if(op is not (95 or 96 or 97))return false;
        int prefix=op==95?16:15;
        if(op==97)
        {
            if(b.Length!=28)throw new InvalidDataException("Hit result boundary");
            result=b.ToArray();P16(result,25,HitFlags(U16(b,25)));
        }
        else
        {
            if(b.Length<prefix || b.Length>65535 || U16(b,2)!=b.Length || b.Length!=prefix+b[prefix-1]*8)
                throw new InvalidDataException("Cast result target boundary");
            result=b.ToArray();
            for(int at=prefix;at<b.Length;at+=8)P16(result,at+4,HitFlags(U16(b,at+4)));
        }
        P16(result,0,(ushort)(op+1));reason="combat result flags";return true;
    }
}

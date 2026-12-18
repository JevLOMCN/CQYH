using System.Buffers.Binary;

// Same-Shipping dispatch registration proves these layouts; the GS owns values,
// eligibility, RNG and persisted counters. This codec never generates a result.
static class SwvenInscriptionCodec
{
    static ushort U16(ReadOnlySpan<byte> b,int at=0)=>BinaryPrimitives.ReadUInt16LittleEndian(b[at..]);
    internal static bool Position(byte container,byte slot)=>container==1||(container==0&&slot==0);
    internal static bool RuneNode(ushort flag)=>flag is 12 or 13 or 14 or 15 or 16 or 19 or 20 or 268 or 269 or 270 or 271 or 272 or 275 or 276;
    static void Need(bool condition,string why){if(!condition)throw new InvalidDataException(why);}
    internal static bool TryDown(ReadOnlySpan<byte> b,out byte[] result,out string reason)
    {
        result=[];reason="not an inscription response";if(b.Length<2)return false;
        ushort op=U16(b),target;
        switch(op)
        {
            case 264:
                Need(b.Length==16&&U16(b,2)<=1,"Advanced rune preview boundary/result");target=267;break;
            case 265:
                Need(b.Length==3&&b[2]<=1,"Rune confirmation boundary/result");target=268;break;
            case 266:
                Need(b.Length==2,"Rune inheritance completion boundary");target=269;break;
            case 267:
                Need(b.Length==8&&U16(b,2)<=1,"Rune preset result boundary/index");target=270;break;
            case 297:
                Need(b.Length==6&&U16(b,2)<=short.MaxValue,"Rune node value boundary");
                if(!RuneNode(U16(b,4))){reason="unverified non-rune node";return false;}
                target=300;break;
            default:return false;
        }
        result=b.ToArray();BinaryPrimitives.WriteUInt16LittleEndian(result,target);
        reason=op==297?"authoritative normal/advanced rune node":"authoritative inscription service response";
        return true;
    }
}

using System.Buffers.Binary;

// Current Shipping CEF000..CEF4B0 / CEFAA0 and B792C0 / B79780.
// Retains Gate/Manage's actual ownership, cost, attachment and persistence checks.
static class SwvenMailCodec
{
    static ushort U16(ReadOnlySpan<byte> b,int at=0)=>BinaryPrimitives.ReadUInt16LittleEndian(b[at..]);
    static uint U32(ReadOnlySpan<byte> b,int at)=>BinaryPrimitives.ReadUInt32LittleEndian(b[at..]);
    static ulong U64(ReadOnlySpan<byte> b,int at)=>BinaryPrimitives.ReadUInt64LittleEndian(b[at..]);
    static void Need(bool ok,string why){if(!ok)throw new InvalidDataException(why);}
    static bool Terminated(ReadOnlySpan<byte> b)=>b.IndexOf((byte)0)>=0;
    public static bool TryUpClear(ReadOnlySpan<byte> b,out byte[] result,out string reason)
    {
        result=[];reason="not mail";if(b.Length<2)return false;ushort op=U16(b);
        switch(op){
        case 547:
            Need(b.Length>=103&&b.Length<=522&&U16(b,2)==b.Length,"Current mail send boundary");
            Need(U32(b,97)==b.Length-102&&b[^1]==0&&b[101..^1].IndexOf((byte)0)<0,"Current mail body byte count");
            Need(Terminated(b.Slice(4,32))&&Terminated(b.Slice(36,61)),"Current mail receiver/subject terminator");
            break;
        case 548:Need(b.Length==2,"Mail list query boundary");break;
        case 549:case 550:case 551:
            // Real client stores uint64 at6; this backend only creates uint32 IDs.
            Need(b.Length==14&&U64(b,6)>0&&U64(b,6)<=uint.MaxValue,"Backend mail ID boundary");break;
        default:return false;
        }
        result=b.ToArray();reason="current mail to authoritative Gate/Manage";return true;
    }
    public static bool TryDown(ReadOnlySpan<byte> b,out byte[] result,out string reason)
    {
        result=[];reason="not mail";if(b.Length<2)return false;ushort op=U16(b);
        switch(op){
        case 574:Need(b.Length==2,"Mail write success boundary");result=b.ToArray();break;
        case 575:
            Need(b.Length>=6&&U16(b,2)==b.Length&&b.Length==6+108*U16(b,4),"Mail list rows");
            for(int i=6;i<b.Length;i+=108)Need(U64(b,i)>0&&U64(b,i)<=uint.MaxValue&&Terminated(b.Slice(i+15,32))&&Terminated(b.Slice(i+47,61)),"Mail list ID/string fields");
            result=b.ToArray();break;
        case 576:
            Need(b.Length==674&&U64(b,666)>0&&U64(b,666)<=uint.MaxValue,"Legacy mail read boundary");
            Need(Terminated(b.Slice(19,32))&&Terminated(b.Slice(51,61))&&Terminated(b.Slice(112,554)),"Mail read string fields");
            // Body starts112 in both; current802 expands body by128, ID now794.
            result=new byte[802];b[..666].CopyTo(result);b.Slice(666,8).CopyTo(result.AsSpan(794));break;
        case 577:case 579:
            Need(b.Length==14&&U64(b,6)>0&&U64(b,6)<=uint.MaxValue,"Mail result ID boundary");result=b.ToArray();break;
        case 578:Need(b.Length==6,"Mail unread count boundary");result=b.ToArray();break;
        default:return false;
        }
        reason="authoritative mail result to current Shipping";return true;
    }
}

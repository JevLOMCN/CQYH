using System.Buffers.Binary;
using System.Text;

// New Shipping ERANK_LIST is not the old WS enum. The backend preserves the
// requested new type in private904 while keeping old clients'604 unchanged.
static class SwvenRankingCodec
{
    static ushort U16(ReadOnlySpan<byte> b,int at=0)=>BinaryPrimitives.ReadUInt16LittleEndian(b[at..]);
    static uint U32(ReadOnlySpan<byte> b,int at)=>BinaryPrimitives.ReadUInt32LittleEndian(b[at..]);
    static void Require(bool condition,string message){if(!condition)throw new InvalidDataException(message);}
    static void P16(byte[] b,ushort op)=>BinaryPrimitives.WriteUInt16LittleEndian(b,op);
    static void Text(ReadOnlySpan<byte> b){int end=b.IndexOf((byte)0);Require(end>=0,"Ranking identity missing terminator");_=new UTF8Encoding(false,true).GetString(b[..end]);}
    public static bool TryUpClear(ReadOnlySpan<byte> b,out byte[] result,out string reason){
        result=[];reason="not a ranking request";if(b.Length<2)return false;
        switch(U16(b)){
        case 605:
            Require(b.Length==10&&U32(b,2)<89&&U32(b,6)<500,"Current ranking type/page boundary");
            result=b.ToArray();P16(result,904);reason="current ranking enum, authoritative MS data";return true;
        case 552:
            Require(b.Length==10&&U32(b,2)!=0,"Rank guild identity query");
            result=b.ToArray();reason="rank guild identity query";return true;
        default:return false;
        }
    }
    public static bool TryDown(ReadOnlySpan<byte> b,out byte[] result,out string reason){
        result=[];reason="not a ranking reply";if(b.Length<2)return false;
        switch(U16(b)){
        case 662:
            Require(b.Length==191&&b[2]<89&&U32(b,7)<=5000,"Ranking rows/count boundary");
            Require(U16(b,3)<=5000&&U16(b,5)<=5000,"Ranking self/history boundary");
            var seen=new HashSet<ulong>();
            for(int i=0;i<10;i++){
                ulong id=BinaryPrimitives.ReadUInt64LittleEndian(b[(11+i*8)..]);
                Require(id<=uint.MaxValue&&(id==0||seen.Add(id)),"Ranking real unique identity");
                Require(U16(b,171+i*2)<=5000,"Ranking previous place boundary");
            }
            Require(seen.Count<=U32(b,7),"Ranking occupied rows exceed total");
            result=b.ToArray();reason="current ranking exact count and authoritative page";return true;
        case 905:
            Require(b.Length==70&&U32(b,2)!=0&&b[38]<=6&&b[39] is 1 or 2,"Current ranking identity boundary");
            Text(b.Slice(6,32));Text(b.Slice(41,25));
            result=b.ToArray();P16(result,513);reason="actual ranking identity including GuildID";return true;
        case 513:
            // Legacy identity notifications outside the current ranking query
            // contain no GuildID. Preserve every known field; do not invent it.
            Require(b.Length==66&&U32(b,2)!=0&&b[38]<=6&&b[39] is 1 or 2,"Legacy identity boundary");
            Text(b.Slice(6,32));Text(b.Slice(41,25));result=new byte[70];b.CopyTo(result);
            reason="legacy identity plus absent GuildID extension";return true;
        case 583:
            Require(b.Length==48&&U32(b,2)!=0,"Rank guild identity boundary");Text(b.Slice(6,25));
            result=b.ToArray();reason="rank guild name/leader/level/member identity";return true;
        default:return false;
        }
    }
}

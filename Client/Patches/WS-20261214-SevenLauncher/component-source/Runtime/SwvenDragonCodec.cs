using System.Buffers.Binary;
using System.Text;
// The private509 carrier is already in the current Shipping schema. Its body
// must bypass the legacy opcode map exactly once; it is never a client opcode.
static class SwvenDragonCodec
{
    static ushort U16(ReadOnlySpan<byte> p,int at=0)=>BinaryPrimitives.ReadUInt16LittleEndian(p[at..]);
    static uint U32(ReadOnlySpan<byte> p,int at)=>BinaryPrimitives.ReadUInt32LittleEndian(p[at..]);
    static void Check(bool valid,string text){if(!valid)throw new InvalidDataException("Dragon "+text);}
    static bool Part(byte n)=>n is 0 or 1 or 3 or 6 or 7 or 8 or 9 or 10;
    static bool OnePart(ReadOnlySpan<byte> p,int at)
    {
        if(at+97>p.Length||!Part(p[at]))return false;
        for(int i=0;i<6;i++)if(U32(p,at+1+i*4)>1||U32(p,at+25+i*12)>2||
            (U32(p,at+29+i*12)==0&&U32(p,at+33+i*12)!=0)||
            (U32(p,at+29+i*12)!=0&&U32(p,at+25+i*12)==0))return false;
        return true;
    }
    public static bool TryDown(ReadOnlySpan<byte> source,out byte[] result,out string meaning)
    {
        result=[];meaning="dragon carrier not present";if(source.Length<2||U16(source)!=509)return false;
        Check(source.Length>=6&&U16(source,2)==source.Length,"carrier boundary");var p=source[4..];int op=U16(p);
        switch(op)
        {
            case 76:
                Check(p.Length==54 && U32(p,38)<=int.MaxValue &&
                    Math.Abs((long)BinaryPrimitives.ReadInt32LittleEndian(p[34..]))<=U32(p,38)
                    && p[42..].IndexOfAnyExcept((byte)0)<0,"awakening experience");
                break;
            case 326:
                Check(p.Length>=912&&U16(p,2)==p.Length&&p[4]<=1&&p[5]==8&&p[6]<=48&&p[7] is >=4 and <=6&&p.Length==912+p[6]*50,"full snapshot shape");
                var seen=new HashSet<byte>();for(int i=0;i<8;i++){int at=136+i*97;Check(OnePart(p,at)&&seen.Add(p[at]),"full part");}
                for(int i=0;i<p[7];i++){var name=p.Slice(8+i*16,16);int n=name.IndexOf((byte)0);Check(n>=0,"record name terminator");_=new UTF8Encoding(false,true).GetCharCount(name[..n]);}
                var records=new HashSet<int>();for(int at=912;at<p.Length;at+=50)Check(p[at]<p[7]&&Part(p[at+1])&&records.Add(p[at]*16+p[at+1]),"record identity");
                break;
            case 327:Check(p.Length==100&&p[2]<=5&&OnePart(p,3),"part acknowledgment");break;
            case 328:Check(p.Length==27&&Part(p[2]),"activation shape");for(int i=0;i<6;i++)Check(U32(p,3+i*4)<=1,"activation flag");break;
            case 329:Check(p.Length==52&&p[2]<6&&Part(p[3]),"record acknowledgment");break;
            case 330:Check(p.Length==7&&U32(p,2)>0&&p[6]<=4,"inheritance appearance");break;
            case 332:Check(p.Length==6&&U32(p,2) is >=4 and <=6,"record slots");break;
            // CAB2F0 -> D672F0 -> D6BC10/type13, private owner-only model.
            case 421:Check(p.Length==34&&U32(p,26)==0&&U32(p,30)==0,"six skill totals boundary");for(int n=0;n<6;n++)Check(U32(p,2+n*4)<=int.MaxValue,"six skill total");break;
            case 9:Check(p.Length==14&&U32(p,2)==1714&&U32(p,6)<=8000000&&U32(p,10)==0,"inheritance UI power");break;
            case 401:Check(p.Length==19&&p[2]<6,"record name acknowledgment");var renamed=p[3..];int end=renamed.IndexOf((byte)0);Check(end>=0,"record name terminator");_=new UTF8Encoding(false,true).GetCharCount(renamed[..end]);break;
            case 345:
                Check(p.Length>=6&&U16(p,2)==p.Length&&U16(p,4) is >0 and <=8&&p.Length==6+U16(p,4)*97,"all-parts recovery");var recovered=new HashSet<byte>();for(int i=0;i<U16(p,4);i++){int at=6+i*97;Check(OnePart(p,at)&&recovered.Add(p[at]),"recovered part");}break;

            default:throw new InvalidDataException("Dragon carrier target");
        }
        result=p.ToArray();
        // Keep the existing server record keys; the native equipment UI uses physical wrist ids.
        static byte ToEquipment(byte part)=>part switch {6=>11,7=>12,_=>part};
        switch(op)
        {
            case 326:
                for(int at=136;at<912;at+=97)result[at]=ToEquipment(result[at]);
                for(int at=913;at<result.Length;at+=50)result[at]=ToEquipment(result[at]);
                break;
            case 327: case 329: result[3]=ToEquipment(result[3]);break;
            case 328: result[2]=ToEquipment(result[2]);break;
            case 345:
                for(int at=6;at<result.Length;at+=97)result[at]=ToEquipment(result[at]);
                break;
        }
        meaning=op==421?"authoritative equipped excellent skill totals":"authoritative current dragon progression";return true;
    }
    public static bool TryUpClear(ReadOnlySpan<byte> p,out byte[] result,out string meaning)
    {
        result=[];meaning="dragon request not present";if(p.Length<2)return false;int op=U16(p);
        int expected=op switch {222=>10,223=>11,224 or 225 or 241=>4,226=>6,227=>2,228=>3,229=>4,235=>19,_=>0};if(expected==0)return false;
        Check(p.Length==expected,"request shape");
        if(op is 222 or 223 or 224 or 225)Check(p[2] is 0 or 1 or 3 or 8 or 9 or 10 or 11 or 12,"equipment part");
        if(op==228)Check(p[2]<=1,"awakening power toggle");
        if(op==229)Check(U16(p,2)!=0,"awakening skill");
        if(op==222)Check(p[3] is >=1 and <=3,"awakening stage");
        if(op==223)Check(p[3] is >=1 and <=3&&(p[3]!=2||p[4] is 0 or 4)&&(p[3]!=3||p[4]<6),"reshape lock");
        if(op is 224 or 225)Check(p[3]<6,"record slot");
        if(op==241)Check(p[2]<=1&&p[3]<6,"restore mode");
        if(op==235){Check(p[2]<6,"rename slot");var name=p[3..];int n=name.IndexOf((byte)0);Check(n>0,"rename terminator");_=new UTF8Encoding(false,true).GetCharCount(name[..n]);}
        result=new byte[p.Length+4];BinaryPrimitives.WriteUInt16LittleEndian(result,910);BinaryPrimitives.WriteUInt16LittleEndian(result.AsSpan(2),checked((ushort)result.Length));p.CopyTo(result.AsSpan(4));if(op is 222 or 223 or 224 or 225)result[6]=p[2] switch {11=>6,12=>7,_=>p[2]};meaning="current dragon request; backend validates materials and progression";return true;
    }
}

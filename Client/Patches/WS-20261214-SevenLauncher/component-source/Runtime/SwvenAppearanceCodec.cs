using System.Buffers.Binary;

// The current client's real wings392/393 are RSA envelopes, while couture419/
//420 are ordinary XOR frames. The backend907 carrier holds only this server's
//authoritative state; it must never be replaced with a recorded realm snapshot.
static class SwvenAppearanceCodec
{
    internal sealed record Frame(ushort Opcode, byte[] Payload, bool Sign);
    static ushort U16(ReadOnlySpan<byte> p,int at=0)=>BinaryPrimitives.ReadUInt16LittleEndian(p[at..]);
    static uint U32(ReadOnlySpan<byte> p,int at)=>BinaryPrimitives.ReadUInt32LittleEndian(p[at..]);
    static void Check(bool ok){if(!ok)throw new InvalidDataException("Appearance packet boundary");}
    internal static bool TryUp(ReadOnlySpan<byte> clear,out byte[] legacy){
        legacy=[];if(clear.Length<2)return false;ushort op=U16(clear),canonical=op;int length=clear.Length;
        switch(op){
        case 89:Check(clear.Length==20);break;
        case 293:Check(clear.Length==2);break; // Actual ASClickWingUpgrade -> D04460.
        case 294:Check(clear.Length==10);break;
        case 295:Check(clear.Length==6);break;
        case 296:Check(clear.Length==2);break;
        case 297:Check(clear.Length==6&&U32(clear,2)<=1);break;
        // Exact current Shipping CD79A0/CD79D0/CD7A10 producers.
        // 523/524 remain backend-only canonical commands, never UI aliases.
        case 338:Check(clear.Length==6);canonical=523;break;
        case 339:Check(clear.Length==10&&U32(clear,2)<3&&U32(clear,6)<=1);canonical=524;length=7;break;
        case 340:Check(clear.Length==2);break;
        // Native AsStrengthenActivate sends 371 and AsStrengthenUpgrade sends 373.
        // The private 906 commands use the opposite numbers. Translate once here.
        case 371:case 373:
            Check(clear.Length==6&&U32(clear,2) is 1 or 2);
            canonical=(ushort)(op==371?373:371);break;
        case 306:case 307:case 308:case 309:case 310:Check(SwvenWushuangCodec.Up(clear));break;
        default:return false;
        }
        legacy=new byte[length+4];BinaryPrimitives.WriteUInt16LittleEndian(legacy,906);
        BinaryPrimitives.WriteUInt16LittleEndian(legacy.AsSpan(2),checked((ushort)legacy.Length));
        clear[..length].CopyTo(legacy.AsSpan(4));BinaryPrimitives.WriteUInt16LittleEndian(legacy.AsSpan(4),canonical);
        if(op==339)legacy[10]=checked((byte)U32(clear,6)); // native int32 bool -> canonical byte, after strict validation.
        for(int i=4;i<legacy.Length;i++)legacy[i]^=129;
        return true;
    }
    internal static bool TryDown(ReadOnlySpan<byte> carrier,out Frame? frame){
        frame=null;if(carrier.Length<2||U16(carrier)!=907)return false;
        Check(carrier.Length>=6&&U16(carrier,2)==carrier.Length);ushort op=U16(carrier,4);var body=carrier[6..];
        switch(op){
        case 274:Check(body.Length==2&&U16(body)==274);frame=new(op,body.ToArray(),false);return true;
        case 434:case 435:{
            Check(body.Length>=8&&U16(body)==op);
            int firstRow=op==434?2:8;
            if(op==434)Check(body.Length==8);
            else Check(U16(body,2)==body.Length && U32(body,4)<=2 && body.Length==8+6*U32(body,4));
            int mask=0;
            for(int i=firstRow;i<body.Length;i+=6){
                int slot=U16(body,i);
                Check(slot is 1 or 2 && (mask&(1<<slot))==0 && U16(body,i+2) is >=1 and <=3 && U16(body,i+4)<=1);
                mask|=1<<slot;
            }
            frame=new(op,body.ToArray(),false);return true;
        }
        case 78:case 406:case 407:case 408:
            Check(SwvenWushuangCodec.Down(op,body));frame=new(op,body.ToArray(),false);return true;
        case 392:
            Check(body.Length>=28&&U32(body,24)<=31&&body.Length==28+U32(body,24)*4);
            Check(U32(body,0)<=1&&U32(body,8)<=65535);
            var seen=new HashSet<uint>();for(int at=28;at<body.Length;at+=4){uint id=U32(body,at);Check(id>=39501&&id<=39526&&seen.Add(id));}
            Check(U32(body,4)==0||seen.Contains(U32(body,4)));var slots=new HashSet<uint>();for(int at=12;at<24;at+=4){uint id=U32(body,at);Check(id==uint.MaxValue||id==0||(seen.Contains(id)&&slots.Add(id)));}frame=new(op,body.ToArray(),true);return true;
        case 393:
            Check(body.Length==8&&U32(body,0)!=0&&(U32(body,4)==0||U32(body,4) is >=39501 and <=39526));
            frame=new(op,body.ToArray(),true);return true;
        case 395:
            Check(body.Length==4&&U32(body,0) is >=39501 and <=39526);
            frame=new(op,body.ToArray(),true);return true;
        case 387:
        case 389:
        case 437:
            if(op==437){
                Check(body.Length==12);
                uint npc=U32(body,0),owner=U32(body,4),expires=U32(body,8);
                Check((npc>>28)==1&&(npc&0x0fffffff)!=0&&(owner>>28)==0&&(owner==0)==(expires==0)&&expires<=int.MaxValue);
            }else Check(body.Length==4&&U32(body,0)<=(op==387?10000u:1u));
            // Native 437 is fixed at 18 bytes. Its handler reads only the
            // three authoritative uint32 fields; the trailing word stays zero.
            byte[] native=new byte[op==437?18:6];
            BinaryPrimitives.WriteUInt16LittleEndian(native,op);body.CopyTo(native.AsSpan(2));
            frame=new(op,native,false);return true;
        case 743:
        case 744:
            int start=op==744?4:0;
            Check(op==744?body.Length>=4&&U32(body,0)<=512&&body.Length==4+U32(body,0)*12:body.Length==12);
            var targets=new HashSet<uint>();
            for(int at=start;at<body.Length;at+=12)
                Check(U16(body,at+2)!=0&&U16(body,at+4)!=0&&U16(body,at+6)==1&&targets.Add(((uint)U16(body,at+2)<<16)|U16(body,at+4)));
            frame=new(op,body.ToArray(),false);return true;
        case 419:
            Check(body.Length>=436&&U16(body)==419&&U16(body,2)==body.Length&&U32(body,4)<=100);
            Check(U32(body,432)<=100&&body.Length==436+U32(body,432)*8);
            for(int at=420;at<432;at+=4)Check(U32(body,at)<=1);
            frame=new(op,body.ToArray(),false);return true;
        case 420:
            Check(body.Length==18&&U16(body)==420&&U32(body,2)!=0);
            frame=new(op,body.ToArray(),false);return true;
        default:throw new InvalidDataException("Unsupported appearance carrier target");
        }
    }
}

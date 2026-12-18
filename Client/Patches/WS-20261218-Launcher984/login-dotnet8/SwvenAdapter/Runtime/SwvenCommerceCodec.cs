using System.Buffers.Binary;

// Owned current Shipping CD48A0..CD49E9 / CF00B0..CF01D0 commerce protocol.
// Requests always go to the authoritative Manage/GS business handlers.
static class SwvenCommerceCodec
{
    static ushort U16(ReadOnlySpan<byte> b,int at=0)=>BinaryPrimitives.ReadUInt16LittleEndian(b[at..]);
    static uint U32(ReadOnlySpan<byte> b,int at)=>BinaryPrimitives.ReadUInt32LittleEndian(b[at..]);
    static void P16(byte[] b,int at,ushort n)=>BinaryPrimitives.WriteUInt16LittleEndian(b.AsSpan(at),n);
    static void P32(byte[] b,int at,uint n)=>BinaryPrimitives.WriteUInt32LittleEndian(b.AsSpan(at),n);
    static void Need(bool ok,string why){if(!ok)throw new InvalidDataException(why);}
    static byte[] Remap(ReadOnlySpan<byte> b,ushort op){byte[] r=b.ToArray();P16(r,0,op);return r;}
    public static bool TryUpClear(ReadOnlySpan<byte> b,out byte[] result,out string reason)
    {
        result=[];reason="not commerce";if(b.Length<2)return false;ushort op=U16(b);
        switch(op){
        case 599:Need(b.Length==2,"Mall balance request");result=Remap(b,598);break;
        case 600:Need(b.Length==6,"Mall catalogue request");result=Remap(b,599);P32(result,2,0);break;
        case 601:Need(b.Length==42&&U32(b,2)>0&&U32(b,6)>0&&U32(b,6)<=1000,"Mall purchase fields");result=Remap(b,600);break;
        case 602:Need(b.Length==2,"Mall history query");result=Remap(b,602);break;
        case 603:Need(b.Length==2,"Mall sale feed query");result=Remap(b,603);break;
        case 614:case 615:case 617:case 618:case 619:case 620:case 621:
            int expected=op is 614 or 615?6:op==617?9:op==618?10:op==619?14:2;
            Need(b.Length==expected,"Current consign request boundary");
            result=new byte[b.Length+4];P16(result,0,908);P16(result,2,checked((ushort)result.Length));P16(result,4,op);b[2..].CopyTo(result.AsSpan(6));break;
        default:return false;
        }
        reason="current commerce to real backend";return true;
    }
    public static bool TryDown(ReadOnlySpan<byte> b,out byte[] result,out string reason)
    {
        result=[];reason="not commerce";if(b.Length<2)return false;ushort op=U16(b);
        if(op==659){Need(b.Length==10,"Mall purchase acknowledgement");result=b.ToArray();}
        else if(op==660){Need(b.Length>=8&&U16(b,2)==b.Length&&U32(b,4)<=1000&&b.Length==8+16*U32(b,4),"Real mall history rows");result=b.ToArray();}
        else if(op==661){Need(b.Length>=8&&U16(b,2)==b.Length&&U32(b,4)<=1000&&b.Length==8+40*U32(b,4),"Real mall sale feed rows");result=b.ToArray();}
        else if(op==658){
            Need(b.Length>=12&&U16(b,2)==b.Length,"Legacy mall catalogue header");uint count=U32(b,8);
            Need(count<=250&&b.Length==12+67*count,"Legacy mall catalogue rows");
            result=new byte[32+260*count];P16(result,0,658);P16(result,2,checked((ushort)result.Length));P32(result,8,count);
            for(int i=0;i<count;i++){
                var row=b.Slice(12+i*67,67);int to=32+i*260;
                P32(result,to,U32(row,0));P32(result,to+4,U32(row,4));
                result[to+8]=0;result[to+9]=row[8];result[to+10]=row[9];result[to+11]=row[10];
                P32(result,to+12,U32(row,15));P32(result,to+16,U32(row,11));P32(result,to+28,row[31]);
                // Shipping mall home reads a separate 1..5 index at row+32. WS only carries popularity.
                // Match configured HotIndex by SKU, never promote an absent or delisted product.
                P32(result,to+32,U32(row,0) switch { 19990001u => 1u, 19990002u => 2u, 19990003u => 3u, 19990004u => 4u, 19990005u => 5u, _ => 0u });
            }
            uint crc=SwvenGameplayCodec.CatalogCrc(result.AsSpan(32));P32(result,4,crc==0?1:crc);
        }
        else if(op==677){
            Need(b.Length>=6&&U16(b,2)==b.Length&&b[4]>=1&&b[4]<=4,"Authoritative consign list");
            bool orders=b[4]==4; // Only history uses28B; active own orders retain24B listing metadata.
            using var stream=new MemoryStream();stream.Write(new byte[orders?5:7]);
            int at=6;for(int i=0;i<b[5];i++){
                Need(b.Length-at>=36,"Consign row header");var row=b.Slice(at,36);at+=36;
                var item=SwvenGameplayCodec.Item19(b[at..],out int used);at+=used;
                var prefix=new byte[orders?28:24];row[..12].CopyTo(prefix);
                if(orders){
                    P32(prefix,8,U32(row,12));P32(prefix,12,U32(row,8));
                    P32(prefix,16,U32(row,28));P32(prefix,20,U32(row,24));P32(prefix,24,U32(item,15));
                }else{
                    P32(prefix,12,U32(row,16));P32(prefix,16,U32(row,24));P32(prefix,20,U32(row,28));
                }
                stream.Write(prefix);stream.Write(item);
            }
            Need(at==b.Length&&stream.Length<=65535,"Consign item boundary");result=stream.ToArray();
            P16(result,0,orders?(ushort)675:(ushort)674);P16(result,2,checked((ushort)result.Length));
            if(orders)result[4]=b[5];else {result[4]=b[4]==3?(byte)2:(byte)0;P16(result,5,b[5]);}
        }
        else if(op==676){Need(b.Length==68,"Legacy external GMM account response");reason="internal consign uses no external account";return false;}
        else return false;
        reason="authoritative current commerce projection";return true;
    }
}

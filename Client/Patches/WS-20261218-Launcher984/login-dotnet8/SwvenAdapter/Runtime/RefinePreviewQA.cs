using static System.Buffers.Binary.BinaryPrimitives;

// One request and one pending confirmation per scene connection.
sealed class RefineSession {
    // Submit both complete client notifications together. Only the first
    // paints a preview. The last record always contains the real bag item.
    public static byte[] ClientUpdate(byte[] display,byte[] saved){
        bool paired=!ReferenceEquals(display,saved);
        var wire=paired?new byte[display.Length+saved.Length]:display;
        if(paired){display.CopyTo(wire,0);saved.CopyTo(wire,display.Length);}
        for(int i=4;i<display.Length;i++)wire[i]^=129;
        if(paired)for(int i=display.Length+4;i<wire.Length;i++)wire[i]^=129;
        return wire;
    }

    readonly object sync=new();
    uint role;
    int slot=-1, pending=-1;
    ulong guid;
    long expiry;
    byte[]? values;
    public sealed record Offer(uint Owner,byte Slot,ulong Guid,uint Template,ushort[] Before,ushort[] After);
    Offer? offer;
    public Offer? Current(uint owner){
        lock(sync){if(owner!=role||Environment.TickCount64>expiry)return null;return offer;}
    }
    public byte[]? Accept(uint owner,Offer chosen){
        lock(sync){
            if(!ReferenceEquals(offer,chosen)||chosen.Owner!=owner||chosen.Guid!=guid||chosen.Slot!=pending||
               Environment.TickCount64>expiry||owner==0)return null;
            if(!SwvenGameplayCodec.TryUpWire(new byte[]{48,1,chosen.Slot},out var cmd,out _)||
               cmd.Length!=3||ReadUInt16LittleEndian(cmd)!=915||cmd[2]!=chosen.Slot)return null;
            Clear();return cmd;
        }
    }
    void Clear(){offer=null;slot=pending=-1;guid=0;values=null;expiry=0;}
    public bool Request(uint owner,int op,byte pos){
        lock(sync){
            if(op==304)return false; // Only the active launcher offer may be accepted.
            Clear();role=owner;
            if(op==343&&owner!=0){slot=pos;expiry=Environment.TickCount64+5000;}
            return true;
        }
    }
    public byte[] Display(uint current,int op,byte[] b,out byte[]? resultFrame){
        lock(sync){
            resultFrame=null;
            if(current==0 || current!=role || op is 17 or 40 or 129 or 137 ||
               Environment.TickCount64>expiry ||
               (op==130 && (b.Length!=4 || (b[2]==1 && (b[3]==slot || b[3]==pending)))) ||
               (op==128 && b.Length>=19 && b[17]==1 && b[18]==pending)){
                Clear();return b;
            }
            if(slot<0)return b;
            if(op==916 && b.Length==20 && ReadUInt16LittleEndian(b)==400){
                values=b;return Array.Empty<byte>();
            }
            if(values==null || op!=128 || b.Length<42 || b[17]!=1 || b[18]!=slot)return b;
            int pos=slot;
            resultFrame=values;
            var ids=values[10..];Clear();
            if(ReadUInt16LittleEndian(b)!=129||ReadUInt16LittleEndian(b.AsSpan(2))!=b.Length||
               b[4]!=19||ReadUInt64LittleEndian(b.AsSpan(5))==0||ReadUInt32LittleEndian(b.AsSpan(13))==0)return b;
            uint flags=ReadUInt32LittleEndian(b.AsSpan(34)),extra=ReadUInt32LittleEndian(b.AsSpan(38));
            int start=42+(int)(flags&1),end=start+2*(System.Numerics.BitOperations.PopCount(flags&30)+(int)(extra&1));
            if(end>b.Length || b.Length>65525)return b;
            var before=new ushort[5];int off=start;
            for(int i=0;i<5;i++)if((i==4?(extra&1):(flags&(2u<<i)))!=0){
                before[i]=ReadUInt16LittleEndian(b.AsSpan(off));off+=2;
            }
            var after=new ushort[5];
            for(int i=0;i<5;i++)after[i]=ReadUInt16LittleEndian(ids.AsSpan(i*2));
            using var dst=new MemoryStream();
            dst.Write(b,0,start);flags&=~30u;extra&=~1u;
            for(int n=0;n<5;n++){
                if(ReadUInt16LittleEndian(ids.AsSpan(n*2))==0)continue;
                if(n==4)extra|=1;else flags|=2u<<n;
                dst.Write(ids,n*2,2);
            }
            if(dst.Length==start)return b;
            dst.Write(b,end,b.Length-end);
            var result=dst.ToArray();
            WriteUInt16LittleEndian(result.AsSpan(2),(ushort)result.Length);
            WriteUInt32LittleEndian(result.AsSpan(34),flags);
            WriteUInt32LittleEndian(result.AsSpan(38),extra);
            pending=pos;guid=ReadUInt64LittleEndian(b.AsSpan(5));expiry=Environment.TickCount64+550000;
            offer=new Offer(role,(byte)pending,guid,ReadUInt32LittleEndian(b.AsSpan(13)),before,after);
            return result;
        }
    }
}

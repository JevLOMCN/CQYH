using System.Buffers.Binary;
using System.Text;

// Current client source:132=public channel chat,526=friend window,529=social.
// Returns clear legacy bytes. The caller masks offset4+ exactly once.
static class SwvenChatCodec
{
    static ushort U16(ReadOnlySpan<byte> b,int at=0)=>BinaryPrimitives.ReadUInt16LittleEndian(b[at..]);
    static uint U32(ReadOnlySpan<byte> b,int at)=>BinaryPrimitives.ReadUInt32LittleEndian(b[at..]);
    static void P16(byte[] b,int at,ushort value)=>BinaryPrimitives.WriteUInt16LittleEndian(b.AsSpan(at),value);
    static void Check(bool valid,string reason){if(!valid)throw new InvalidDataException("Chat "+reason);}
    static void Text(ReadOnlySpan<byte> b){
        Check(b.Length>=2&&b.Length<=257&&b[^1]==0&&b[..^1].IndexOf((byte)0)<0,"text boundary");
        try{_=new UTF8Encoding(false,true).GetString(b[..^1]);}catch(DecoderFallbackException){throw new InvalidDataException("Chat invalid UTF8");}
    }
    internal static bool IsUp(ushort op)=>op is 132 or 526 or 529;
    internal static bool TryDown(ReadOnlySpan<byte> source,out byte[] result,out string reason){
        result=[];reason="not friend chat";if(source.Length<2||U16(source)!=537)return false;
        Check(source.Length>=11&&source.Length<=65535&&U16(source,2)==source.Length,"friend reply frame boundary");
        // Only the MS can supply this level: never fill a guessed role level or
        // reinterpret the first six text bytes as the current expanded header.
        if(source.Length<19||!source.Slice(source.Length-8,4).SequenceEqual("WSF1"u8)||source[^9]!=0){reason="chat channel=friend route=missing-authoritative-level";return false;}
        uint level=U32(source,source.Length-4);Check(level<=255,"friend sender level");
        var text=source.Slice(9,source.Length-17);Text(text);
        uint sender=U32(source,4);Check(sender>0&&(sender>>28)==0,"friend sender identity");
        result=new byte[15+text.Length];P16(result,0,537);P16(result,2,checked((ushort)result.Length));
        source.Slice(4,4).CopyTo(result.AsSpan(4));BinaryPrimitives.WriteUInt32LittleEndian(result.AsSpan(8),level);
        result[12]=source[8];
        // Existing MS friend flow sends only to the other online friend. The
        // server already filters the final text; no client-side claim is added.
        result[13]=0;result[14]=0;text.CopyTo(result.AsSpan(15));
        reason=$"chat channel=friend sender=0x{sender:X8} roleLv={level} route=537";return true;
    }
    internal static bool TryUpClear(ReadOnlySpan<byte> clear,out byte[] result,out string reason){
        result=[];reason="not chat";if(clear.Length<2)return false;
        ushort op=U16(clear);if(!IsUp(op))return false;
        Check(clear.Length>=11&&clear.Length<=65535&&U16(clear,2)==clear.Length,"declared frame boundary");
        uint target=U32(clear,4);byte raw=clear[8];
        if(op==526){
            Text(clear[9..]);
            if(target==0||(target>>28)!=0){reason=$"chat channel=friend target=0x{target:X8} route=unavailable-target";return false;}
            result=clear.ToArray();reason=$"chat channel=friend target=0x{target:X8} color={raw} route=526";return true;
        }
        byte location=(byte)(raw&15);int hint=raw>>4;
        if(op==132){
            Text(clear[9..]);
            string channel=target switch{0x90000001=>"nearby",0x90000002=>"scene",0x90000003=>"world",0x90000004=>"cross-group",_=>"unknown"};
            // Current C2S normal speech is zero (Dec08 strict capture and the
            // owned Dec12 UI reproduce agree). Native C2G normal is one. This
            // is an upstream conversion only: existing S2C location1/3 stays.
            byte backendLocation=location==0?(byte)1:location;
            reason=$"chat channel={channel} target=0x{target:X8} location={location} backendLocation={backendLocation} clientHint={hint}";
            Check(hint<=1,"unknown public flag bits");
            if((target!=0x90000001&&target!=0x90000002&&target!=0x90000003)||
               (backendLocation!=1&&!(target==0x90000003&&backendLocation==6))){reason+=" route=unavailable-channel";return false;}
            result=clear.ToArray();P16(result,0,131);
            // The new field is location:4/clientGMHint:4. The backend expects a
            // plain location byte and performs its own GM authorization.
            result[8]=backendLocation;reason+=clear[9]=='.'&&clear[10]!=0?" route=gm-via-authoritative-chat":" route=131";return true;
        }
        // Social sender adds one location byte absent from native C2M_CHAT_MESSAGE.
        reason=$"chat channel={(target==0?"named-whisper":(target>>28) switch{0=>"whisper",6=>"guild",7=>"team",_=>"unavailable"})} target=0x{target:X8} location={location} clientHint={hint}";
        if((target>>28)!=0&&(target>>28)!=6&&(target>>28)!=7){reason+=" route=unavailable-channel";return false;}
        if(target==0){
            int first=clear[9..].IndexOf((byte)0);Check(first>=1&&9+first+1<clear.Length,"named whisper strings");
            Text(clear.Slice(9,first+1));var name=clear[(10+first)..];Check(name.Length<=32,"whisper target name length");Text(name);
            Check(clear.Length-9<=256,"combined named whisper limit");
        }else Text(clear[9..]);
        // Native social handler limits all text, including terminator, to256.
        Check(clear.Length-9<=256,"native social text limit");
        result=new byte[clear.Length-1];clear[..8].CopyTo(result);clear[9..].CopyTo(result.AsSpan(8));P16(result,2,checked((ushort)result.Length));
        reason+=" route=529";return true;
    }
}

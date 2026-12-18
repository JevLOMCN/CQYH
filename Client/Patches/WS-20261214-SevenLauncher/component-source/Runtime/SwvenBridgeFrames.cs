using System.Buffers.Binary;

// Transport boundaries shared by the real bridge and isolated managed checks.
// Private907 carries new appearance state; it is never a native client opcode.
static class SwvenBridgeFrames
{
    internal static int BackendLength(ushort opcode,bool hasProfile,ReadOnlySpan<int> sizes)=>opcode switch {
        509=>-1,905=>70,907=>-1,1012=>3,1004=>849,1005=>96,1003=>6,9=>14,
        _=>hasProfile&&opcode<sizes.Length?sizes[opcode]:0
    };

    internal static byte[] EncodeAppearance(SwvenAppearanceCodec.Frame frame,RsaFrameCodec codec)
    {
        if(frame.Sign){
            if(frame.Opcode is not (392 or 393 or 395))throw new InvalidDataException("Appearance signed target");
            // SignFrame includes its native variable header and one transport XOR.
            return codec.SignFrame(frame.Opcode,frame.Payload);
        }
        if(frame.Opcode is not (78 or 274 or 387 or 389 or 406 or 407 or 408 or 419 or 420 or 434 or 435 or 437)||frame.Payload.Length<2||
           BinaryPrimitives.ReadUInt16LittleEndian(frame.Payload)!=frame.Opcode)
            throw new InvalidDataException("Appearance ordinary target");
        int expected=SwvenGameplayProfile.Sizes[frame.Opcode];
        if(expected==0||(expected>0&&expected!=frame.Payload.Length)||
           (expected==-1&&(frame.Payload.Length<4||BinaryPrimitives.ReadUInt16LittleEndian(frame.Payload.AsSpan(2))!=frame.Payload.Length)))
            throw new InvalidDataException("Appearance ordinary profile boundary");
        var result=(byte[])frame.Payload.Clone();
        for(int i=4;i<result.Length;i++)result[i]^=129;
        return result;
    }
}

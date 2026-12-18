using System.Buffers.Binary;

// Only a genuine canonical150 emitted by this GS/Gate enters the existing
// signed12 channel. Never send clear150 as native152: its parser has an
// additional eight-byte packet-cipher header before the real body.
static class CanonicalDropEnvelope
{
 static uint U32(ReadOnlySpan<byte> b,int at)=>BinaryPrimitives.ReadUInt32LittleEndian(b[at..]);
 internal static bool TryEncode(ReadOnlySpan<byte> b,uint role,ulong epoch,out byte[] result)
 {
  result=[];
  if(role==0||role>=0x10000000u||epoch==0||b.Length<30||b.Length>59763||
     BinaryPrimitives.ReadUInt16LittleEndian(b)!=150||BinaryPrimitives.ReadUInt16LittleEndian(b[2..])!=b.Length)return false;
  uint owners=U32(b,26);
  if(owners>(b.Length-30)/4||b.Length!=30+(long)owners*4||(U32(b,8)>>28)!=5||U32(b,18)>int.MaxValue||U32(b,22)==0||U32(b,22)>int.MaxValue)return false;
  for(int i=0;i<owners;i++){uint owner=U32(b,30+i*4);if(owner==0||owner>=0x10000000u)return false;}
  result=new byte[24+b.Length];"OWNDROP1"u8.CopyTo(result);
  BinaryPrimitives.WriteUInt16LittleEndian(result.AsSpan(8),150);
  BinaryPrimitives.WriteUInt16LittleEndian(result.AsSpan(10),checked((ushort)b.Length));
  BinaryPrimitives.WriteUInt32LittleEndian(result.AsSpan(12),role);
  BinaryPrimitives.WriteUInt64LittleEndian(result.AsSpan(16),epoch);
  b.CopyTo(result.AsSpan(24));return true;
 }
}

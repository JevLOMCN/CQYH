using System.Buffers.Binary;

// The current392 dispatch forwards to a separate MirG interface. Its complete
// snapshot did not reach the native wing manager. Use our existing signed12
// channel, bound to the actual selected local role/epoch, for this snapshot.
// Native393 remains on its proved original Shipping appearance path.
static class CanonicalWingEnvelope {
 public static bool TryEncode(ReadOnlySpan<byte> source,uint role,ulong epoch,out byte[] result){
  result=[];
  if(source.Length<6||BinaryPrimitives.ReadUInt16LittleEndian(source)!=907||BinaryPrimitives.ReadUInt16LittleEndian(source[4..])!=392)return false;
  if(!SwvenAppearanceCodec.TryDown(source,out var frame)||frame is null||!frame.Sign||frame.Opcode!=392)throw new InvalidDataException("Wing snapshot projection unavailable");
  if(role==0||role>=0x10000000||epoch==0)throw new InvalidDataException("Wing snapshot selection boundary");
  result=new byte[24+frame.Payload.Length];"OWNWING1"u8.CopyTo(result);
  BinaryPrimitives.WriteUInt16LittleEndian(result.AsSpan(8),392);
  BinaryPrimitives.WriteUInt16LittleEndian(result.AsSpan(10),checked((ushort)frame.Payload.Length));
  BinaryPrimitives.WriteUInt32LittleEndian(result.AsSpan(12),role);
  BinaryPrimitives.WriteUInt64LittleEndian(result.AsSpan(16),epoch);
  frame.Payload.CopyTo(result,24);return true;
 }
}

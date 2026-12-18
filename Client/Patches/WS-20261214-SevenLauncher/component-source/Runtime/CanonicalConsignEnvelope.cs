using System.Buffers.Binary;

// Only authoritative own ACTIVE consignments use this signed UI bridge.
// History kind4 stays on the client's normal675 path.
static class CanonicalConsignEnvelope {
 public static bool TryEncode(ReadOnlySpan<byte> source,uint role,ulong epoch,out byte[] result){
  result=[];
  if(source.Length<2||BinaryPrimitives.ReadUInt16LittleEndian(source)!=677)return false;
  // Validate the complete backend/item boundary before trusting kind/count.
  if(!SwvenCommerceCodec.TryDown(source,out var mapped,out _))throw new InvalidDataException("Consign projection unavailable");
  if(source[4]!=2)return false;
  if(role==0||role>=0x10000000||epoch==0||mapped.Length<7||BinaryPrimitives.ReadUInt16LittleEndian(mapped)!=674)
   throw new InvalidDataException("Own-selling selection boundary");
  result=new byte[24+mapped.Length];"OWNCONS2"u8.CopyTo(result);
  BinaryPrimitives.WriteUInt16LittleEndian(result.AsSpan(8),674);
  BinaryPrimitives.WriteUInt16LittleEndian(result.AsSpan(10),checked((ushort)mapped.Length));
  BinaryPrimitives.WriteUInt32LittleEndian(result.AsSpan(12),role);
  BinaryPrimitives.WriteUInt64LittleEndian(result.AsSpan(16),epoch);
  mapped.CopyTo(result,24);return true;
 }
}

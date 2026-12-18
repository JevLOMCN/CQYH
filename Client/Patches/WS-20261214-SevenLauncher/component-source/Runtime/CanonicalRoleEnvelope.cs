using System.Buffers.Binary;

// Owned diagnostic client only. Carries the REAL decoded current C++ role
// packet; it is not the unrelated client's partially recovered 150B layout.
// The outer RSA type1 frame authenticates this envelope with the launcher's
// per-run key. The client adapter must independently validate every field.
static class CanonicalRoleEnvelope {
 public static byte[] Encode(ReadOnlySpan<byte> decoded){
  if(decoded.Length<2)throw new InvalidDataException("Truncated own role packet");
  ushort op=BinaryPrimitives.ReadUInt16LittleEndian(decoded);
  if(!((op==1004&&decoded.Length==849&&decoded[2]<=9)||(op==1005&&decoded.Length==96)||(op is >=1006 and <=1008&&decoded.Length==6)||(op==1009&&decoded.Length==2)))throw new InvalidDataException("Unexpected own role envelope boundary");
  byte[] output=new byte[12+decoded.Length];"OWNROLE1"u8.CopyTo(output);
  BinaryPrimitives.WriteUInt16LittleEndian(output.AsSpan(8),op);
  BinaryPrimitives.WriteUInt16LittleEndian(output.AsSpan(10),checked((ushort)decoded.Length));decoded.CopyTo(output.AsSpan(12));return output;
 }
}

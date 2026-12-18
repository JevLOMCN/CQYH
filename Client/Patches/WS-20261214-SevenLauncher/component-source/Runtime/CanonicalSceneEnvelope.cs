using System.Buffers.Binary;

// Per-launch owned diagnostics only. SignFrame authenticates this envelope;
// this is not the proprietary client's 1264/820-byte scene format.
static class CanonicalSceneEnvelope {
 public static byte[] Encode(ReadOnlySpan<byte> decoded,uint selectedRole,ulong acceptedSelectionEpoch){
  if(selectedRole==0||selectedRole>=0x10000000||acceptedSelectionEpoch==0||decoded.Length<2)
   throw new InvalidDataException("No actual accepted owned selection");
  ushort op=BinaryPrimitives.ReadUInt16LittleEndian(decoded);
  if(op==12){
   if(decoded.Length!=176||BinaryPrimitives.ReadUInt32LittleEndian(decoded[34..])!=selectedRole)
    throw new InvalidDataException("Begin packet does not match the actual selected role");
  }else if(op==14){
   if(decoded.Length!=1413||BinaryPrimitives.ReadUInt16LittleEndian(decoded[2..])!=1413||decoded[4]!=0||decoded[5]!=0)
    throw new InvalidDataException("Unexpected current C++ attribute table");
   for(int id=0;id<=200;id++)if(decoded[6+id*7]!=id||decoded[11+id*7]!=0||decoded[12+id*7]!=0)
    throw new InvalidDataException("Attribute table identifier/reserved layout differs");
  }else if(op==15){
   if(decoded.Length!=11)throw new InvalidDataException("Container size source boundary");
  }else if(op==39){
   if(decoded.Length!=17||BinaryPrimitives.ReadUInt32LittleEndian(decoded[2..])==0||BinaryPrimitives.ReadUInt32LittleEndian(decoded[6..])==0)throw new InvalidDataException("Enter scene boundary");
  }else if(op==41){
   if(decoded.Length!=23||BinaryPrimitives.ReadUInt32LittleEndian(decoded[6..])==0||BinaryPrimitives.ReadUInt32LittleEndian(decoded[10..])==0||decoded[22]>1)throw new InvalidDataException("Change scene boundary");
  }else throw new InvalidDataException("Unsupported canonical scene packet");
  byte[] result=new byte[24+decoded.Length];"OWNSCNE1"u8.CopyTo(result);
  BinaryPrimitives.WriteUInt16LittleEndian(result.AsSpan(8),op);
  BinaryPrimitives.WriteUInt16LittleEndian(result.AsSpan(10),checked((ushort)decoded.Length));
  BinaryPrimitives.WriteUInt32LittleEndian(result.AsSpan(12),selectedRole);
  BinaryPrimitives.WriteUInt64LittleEndian(result.AsSpan(16),acceptedSelectionEpoch);
  decoded.CopyTo(result.AsSpan(24));return result;
 }
}

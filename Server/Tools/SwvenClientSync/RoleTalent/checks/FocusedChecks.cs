using System.Buffers.Binary;
int n=0;void Check(bool x){if(!x)throw new Exception("Check "+n);n++;}
byte[] Frame(int op,int size){var b=new byte[size];BinaryPrimitives.WriteUInt16LittleEndian(b,(ushort)op);return b;}
foreach(var (op,size) in new[]{(1004,849),(1005,96),(1006,6),(1007,6),(1008,6),(1009,2)}){
 var b=Frame(op,size);var e=CanonicalRoleEnvelope.Encode(b);Check(e.AsSpan(0,8).SequenceEqual("OWNROLE1"u8));Check(BinaryPrimitives.ReadUInt16LittleEndian(e.AsSpan(8))==op);Check(BinaryPrimitives.ReadUInt16LittleEndian(e.AsSpan(10))==size);Check(e.AsSpan(12).SequenceEqual(b));
 for(int cut=1;cut<=2;cut++){bool bad=false;try{CanonicalRoleEnvelope.Encode(b[..^cut]);}catch(InvalidDataException){bad=true;}Check(bad);}
}
for(byte career=0;career<7;career++){
 var old=Frame(360,82);BinaryPrimitives.WriteUInt32LittleEndian(old.AsSpan(2),1234);for(int i=10;i<82;i++)old[i]=(byte)i;
 Check(SwvenGameplayCodec.TryDown(old,out var mapped,out _,career));Check(mapped.Length==94&&BinaryPrimitives.ReadUInt16LittleEndian(mapped)==363);Check(BinaryPrimitives.ReadUInt16LittleEndian(mapped.AsSpan(6))==career);Check(mapped.AsSpan(10,72).SequenceEqual(old.AsSpan(10)));Check(BinaryPrimitives.ReadUInt32LittleEndian(mapped.AsSpan(90))==int.MaxValue);Check(mapped.AsSpan(82,8).IndexOfAnyExcept((byte)0)<0);
}
for(int op=259;op<=261;op++)for(uint slot=0;slot<7;slot++){
 var b=Frame(op,op==260?6:10);BinaryPrimitives.WriteUInt32LittleEndian(b.AsSpan(2),slot);if(op==261)BinaryPrimitives.WriteUInt32LittleEndian(b.AsSpan(6),2);for(int i=4;i<b.Length;i++)b[i]^=129;
 bool ok=SwvenGameplayCodec.TryUpWire(b,out var r,out _);Check(ok==(slot<7));if(ok){Check(BinaryPrimitives.ReadUInt16LittleEndian(r)==op-2);Check(r.AsSpan(2).SequenceEqual(b.AsSpan(2)));}
}
var seven=Frame(360,94);seven[2]=1;for(int i=82;i<94;i++)seven[i]=(byte)i;Check(SwvenGameplayCodec.TryDown(seven,out var sevenMapped,out _,6));Check(sevenMapped.AsSpan(82).SequenceEqual(seven.AsSpan(82)));var invalid=Frame(360,82);invalid[2]=1;Check(!SwvenGameplayCodec.TryDown(invalid,out _,out _));Check(!SwvenGameplayCodec.TryDown(invalid,out _,out _,7));
Console.WriteLine($"PASS {n} focused signed lifecycle/talent translation checks; seventh real row retained; new seal formulas remain unimplemented.");


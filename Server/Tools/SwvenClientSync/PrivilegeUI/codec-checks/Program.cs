using System.Buffers.Binary;
int checks=0;void Check(bool ok,string why){checks++;if(!ok)throw new Exception(why);}
for(int id=1;id<=255;id++)foreach(uint minutes in new uint[]{0,1,10080,20160,0xffffffff}){
 var b=new byte[7];BinaryPrimitives.WriteUInt16LittleEndian(b,213);b[2]=(byte)id;BinaryPrimitives.WriteUInt32LittleEndian(b.AsSpan(3),minutes);
 Check(SwvenGameplayCodec.TryDown(b,out var mapped,out _)&&BinaryPrimitives.ReadUInt16LittleEndian(mapped)==215&&mapped.AsSpan(2).SequenceEqual(b.AsSpan(2)),"Add title must preserve ID and already-converted minutes");
}
for(int id=1;id<=255;id++)for(int reason=0;reason<4;reason++){
 byte[] b=[214,0,(byte)id,(byte)reason];Check(SwvenGameplayCodec.TryDown(b,out var mapped,out _)&&mapped.SequenceEqual(new byte[]{216,0,(byte)id,(byte)reason}),"Delete title must preserve reason");
}
foreach(int op in new[]{213,214})foreach(int len in new[]{2,3,5,6,8,9}){
 var b=new byte[len];BinaryPrimitives.WriteUInt16LittleEndian(b,(ushort)op);bool refused=false;try{refused=!SwvenGameplayCodec.TryDown(b,out _,out _);}catch(InvalidDataException){refused=true;}Check(refused,"Malformed title frame");
}
for(int kind=0;kind<=255;kind++){
 Check(SwvenPrivilegeCodec.TryUpClear(new byte[]{110,2,(byte)kind,1},out var b,out _)&&b.SequenceEqual(new byte[]{101,2,(byte)(kind is 7 or 10?7:0),1}),"Only the two Supreme aliases may purchase tier7");
}
Console.WriteLine($"PASS {checks} actual Runtime title/alias checks");

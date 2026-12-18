using System.Buffers.Binary;
int checks=0;void C(bool x){checks++;if(!x)throw new Exception("check "+checks);}
byte[] Wire(ushort op,int size){var b=new byte[size];BinaryPrimitives.WriteUInt16LittleEndian(b,op);return b;}
void Xor(byte[] b){for(int i=4;i<b.Length;i++)b[i]^=129;}
var upload=Wire(138,1284);BinaryPrimitives.WriteUInt16LittleEndian(upload.AsSpan(2),1284);
for(int i=0;i<256;i++){upload[4+i*5]=(byte)i;BinaryPrimitives.WriteUInt32LittleEndian(upload.AsSpan(5+i*5),unchecked((uint)(i*0x1020304)));}
Xor(upload);C(SwvenGameplayCodec.TryUpWire(upload,out var translated,out _));C(translated.Length==1284);C(BinaryPrimitives.ReadUInt16LittleEndian(translated)==137);
Xor(upload);Xor(translated);C(upload.AsSpan(2).SequenceEqual(translated.AsSpan(2)));C(translated[1279]==255);
var dup=(byte[])upload.Clone();dup[1279]=128;Xor(dup);bool rejected=false;try{SwvenGameplayCodec.TryUpWire(dup,out _,out _);}catch(InvalidDataException){rejected=true;}C(rejected);
var snapshot=Wire(900,1026);for(int i=0;i<256;i++)BinaryPrimitives.WriteUInt32LittleEndian(snapshot.AsSpan(2+4*i),unchecked((uint)(i*0x1020304)));
C(SwvenGameplayCodec.TryDown(snapshot,out var sync,out _));C(sync.Length==1026&&BinaryPrimitives.ReadUInt16LittleEndian(sync)==188);C(sync.AsSpan(2).SequenceEqual(snapshot.AsSpan(2)));
for(int i=128;i<256;i++)C(BinaryPrimitives.ReadUInt32LittleEndian(sync.AsSpan(2+4*i))==unchecked((uint)(i*0x1020304)));
foreach(var (op,size,target) in new (ushort,int,ushort)[]{(267,26,900),(269,386,901),(268,20,902),(353,66,903),(271,6,269)}){var frame=Wire(op,size);for(int i=4;i<size;i++)frame[i]=(byte)(op==271?0:i);Xor(frame);C(SwvenGameplayCodec.TryUpWire(frame,out var got,out _));C(BinaryPrimitives.ReadUInt16LittleEndian(got)==target&&got.Length==size);C(got.AsSpan(2).SequenceEqual(frame.AsSpan(2)));}
var active=Wire(370,6);active[2]=1;C(SwvenGameplayCodec.TryDown(active,out var result,out _));C(result[0]==117&&result[1]==1&&result[2]==0);
var membership=Wire(322,59);BinaryPrimitives.WriteUInt16LittleEndian(membership.AsSpan(2),59);membership[5]=7;membership[23]=7;C(SwvenGameplayCodec.TryDown(membership,out result,out _));C(BinaryPrimitives.ReadUInt16LittleEndian(result)==325&&result[5]==10&&result[23]==7);
foreach(int badSize in new[]{65,67}){var bad=Wire(353,badSize);bool rejectedSize=false;try{SwvenGameplayCodec.TryUpWire(bad,out _,out _);}catch(InvalidDataException){rejectedSize=true;}C(rejectedSize);}
Console.WriteLine($"PASS {checks} settings256/native188/new battle-filter/pause/privilege checks");

foreach(byte state in new byte[]{0,1}){var b=Wire(370,6);b[2]=state;C(SwvenGameplayCodec.TryDown(b,out var ack,out _));C(ack.Length==6&&BinaryPrimitives.ReadUInt16LittleEndian(ack)==373);C(BinaryPrimitives.ReadUInt32LittleEndian(ack.AsSpan(2))==0);}
foreach(int length in new[]{5,7}){bool invalid=false;try{SwvenGameplayCodec.TryDown(Wire(370,length),out _,out _);}catch(InvalidDataException){invalid=true;}C(invalid);}
var wrong=Wire(370,6);wrong[2]=2;bool invalidFlag=false;try{SwvenGameplayCodec.TryDown(wrong,out _,out _);}catch(InvalidDataException){invalidFlag=true;}C(invalidFlag);
Console.WriteLine($"PASS {checks}: native373 acceptance result, enabled/disabled, rejected malformed data and prior mappings");
foreach(byte period in new byte[]{1,2})foreach(byte day in new byte[]{0,6,27}){var q=Wire(218,4);q[2]=period;q[3]=day;C(SwvenGameplayCodec.TryUpWire(q,out var got,out _));C(got[0]==216&&got[1]==0&&got[2]==period&&got[3]==day);}
var legacy=Wire(322,59);BinaryPrimitives.WriteUInt16LittleEndian(legacy.AsSpan(2),59);legacy[5]=7;legacy[14]=7;legacy[23]=7;for(int at=24,i=1;at<59;at+=5,i++)legacy[at]=(byte)i;C(SwvenGameplayCodec.TryDown(legacy,out var upgraded,out _));C(upgraded[5]==10&&upgraded[14]==10&&upgraded[54]==10);C(upgraded.AsSpan(6,8).SequenceEqual(legacy.AsSpan(6,8))&&upgraded.AsSpan(15,8).SequenceEqual(legacy.AsSpan(15,8)));Console.WriteLine($"PASS {checks}: Supreme identity projection and current/previous claims");
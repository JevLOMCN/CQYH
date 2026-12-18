using System.Buffers.Binary;
const string root="D:/1.05/compat-audit-20261213/v78-drop-display";
int checks=0;void Check(bool ok){checks++;if(!ok)throw new Exception("Drop boundary check "+checks);}
var original=File.ReadAllBytes(root+"/fixtures/actual150.bin");
Check(CanonicalDropEnvelope.TryEncode(original,192,7,out var env));Check(env.Length==54&&env.AsSpan(24).SequenceEqual(original));Check(env.AsSpan(0,8).SequenceEqual("OWNDROP1"u8));
for(uint role=0;role<300;role++)foreach(ulong epoch in new ulong[]{0,1,7,ulong.MaxValue})Check(CanonicalDropEnvelope.TryEncode(original,role,epoch,out _)==(role>0&&epoch>0));
foreach(int size in Enumerable.Range(0,30)){Check(!CanonicalDropEnvelope.TryEncode(original.AsSpan(0,size),192,1,out _));}
for(int owners=0;owners<100;owners++){
 var b=new byte[30+owners*4];original.CopyTo(b,0);BinaryPrimitives.WriteUInt16LittleEndian(b.AsSpan(2),(ushort)b.Length);BinaryPrimitives.WriteUInt32LittleEndian(b.AsSpan(26),(uint)owners);
 for(int i=0;i<owners;i++)BinaryPrimitives.WriteUInt32LittleEndian(b.AsSpan(30+i*4),(uint)i+1);
 Check(CanonicalDropEnvelope.TryEncode(b,192,1,out var encoded)&&encoded.AsSpan(24).SequenceEqual(b));
 if(owners>0){BinaryPrimitives.WriteUInt32LittleEndian(b.AsSpan(30),0);Check(!CanonicalDropEnvelope.TryEncode(b,192,1,out _));}
 BinaryPrimitives.WriteUInt32LittleEndian(b.AsSpan(26),uint.MaxValue);Check(!CanonicalDropEnvelope.TryEncode(b,192,1,out _));
}
foreach(int offset in new[]{0,2,8,18,22,26}){var b=(byte[])original.Clone();BinaryPrimitives.WriteUInt32LittleEndian(b.AsSpan(offset),uint.MaxValue);Check(!CanonicalDropEnvelope.TryEncode(b,192,1,out _));}
using(var codec=new RsaFrameCodec()){codec.VerifySelf();var wire=codec.SignFrame(12,env);Check(wire.Length==132&&BinaryPrimitives.ReadUInt16LittleEndian(wire)==12);}
Console.WriteLine($"PASS {checks} real drop150 envelope/length/identity/owner/RSA checks; no network or game process");

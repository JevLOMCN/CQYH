using System.Buffers.Binary;
using System.Net;
using System.Net.Sockets;
using System.Reflection;
int checks=0;void C(bool ok,string why){checks++;if(!ok)throw new Exception(why);}
byte[] Frame(ushort op,int len){var b=new byte[len];BinaryPrimitives.WriteUInt16LittleEndian(b,op);for(int i=2;i<len;i++)b[i]=(byte)(i*17);return b;}
byte[] Xor(byte[] b){b=(byte[])b.Clone();for(int i=4;i<b.Length;i++)b[i]^=129;return b;}
async Task<(TcpClient,TcpClient)> Pair(){var l=new TcpListener(IPAddress.Loopback,0);l.Start();var a=new TcpClient{NoDelay=true};var accept=l.AcceptTcpClientAsync();await a.ConnectAsync(IPAddress.Loopback,((IPEndPoint)l.LocalEndpoint).Port);var b=await accept;l.Stop();return(a,b);}
var cases=new (ushort op,int len,ushort old)[]{(53,4,53),(54,2,54),(55,4,55),(94,8,93),(95,2,94)};
foreach(var (op,len,old) in cases){
 C(SwvenGameplayCodec.ClientLength(op)==len,"repair boundary "+op);
 var plain=Frame(op,len);var wire=Xor(plain);C(SwvenGameplayCodec.TryUpWire(wire,out var mapped,out _),"route repair "+op);
 var expected=plain.ToArray();BinaryPrimitives.WriteUInt16LittleEndian(expected,old);
 C(mapped.AsSpan().SequenceEqual(Xor(expected)),"exact container/slot/oil fields "+op);
 foreach(int wrong in new[]{len-1,len+1}){bool reject=false;try{var malformed=new byte[wrong]; Frame(op,len).AsSpan(0,wrong<len?wrong:len).CopyTo(malformed); reject=!SwvenGameplayCodec.TryUpWire(malformed,out _,out _);}catch(InvalidDataException){reject=true;}C(reject,"reject wrong repair length");}
}
// Invoke the real production stream parser on ephemeral loopback pairs, no game/server connection.
using var rsa=new RsaFrameCodec();var logs=new List<string>();
using var bridge=new OwnedLoginBridge(()=>Task.FromResult(new string('0',32)),logs.Add,rsa,canonicalScene:true);
var (writer,source)=await Pair();var(destination,reader)=await Pair();
using(writer)using(source)using(destination)using(reader){
 var task=(Task)typeof(OwnedLoginBridge).GetMethod("SceneUpstream",BindingFlags.Instance|BindingFlags.NonPublic)!.Invoke(bridge,new object[]{source.GetStream(),destination.GetStream()})!;
 using var input=new MemoryStream();using var expected=new MemoryStream();
 for(int round=0;round<3;round++)foreach(var(op,len,old) in cases){
   var request=Frame(op,len);input.Write(Xor(request));BinaryPrimitives.WriteUInt16LittleEndian(request,old);expected.Write(Xor(request));
   // A repair must not quarantine the following move, heartbeat, or saved logout.
   foreach(var(next,n,legacy)in new(ushort,int,ushort)[]{(17,6,17),(23,6,23),(185,2,183)}){
     var b=Frame(next,n);input.Write(Xor(b));BinaryPrimitives.WriteUInt16LittleEndian(b,legacy);expected.Write(Xor(b));
   }
 }
 var bytes=input.ToArray();for(int i=0;i<bytes.Length;i++)await writer.GetStream().WriteAsync(bytes.AsMemory(i,1));
 writer.Client.Shutdown(SocketShutdown.Send);
 try{await task.WaitAsync(TimeSpan.FromSeconds(5));throw new Exception("EOF expected");}catch(EndOfStreamException){}
 var actual=new byte[expected.Length];using var timeout=new CancellationTokenSource(5000);await reader.GetStream().ReadExactlyAsync(actual,timeout.Token);
 C(actual.AsSpan().SequenceEqual(expected.ToArray()),"real TCP parser retains every request after all repair kinds");
 C(reader.Available==0,"no extra stream bytes");C(!logs.Any(x=>x.Contains("quarantined")||x.Contains("unsupported")),"no repair quarantined/skipped");
 C(logs.Count(x=>x.StartsWith("Gameplay upstream 54->54"))==3,"all three shop-all repair requests forwarded");
 C(logs.Count(x=>x.StartsWith("Gameplay upstream 94->93"))==3,"all three portable-single repair requests forwarded");
}
C(SwvenGameplayCodec.TryDown(new byte[]{134,0},out var reply,out _)&&reply.SequenceEqual(new byte[]{135,0}),"real repair completion remap retained");
Console.WriteLine($"PASS {checks}: five repair routes, exact fields/XOR, wrong lengths, actual split TCP parser, subsequent movement/heartbeat/logout. GUI by user.");
namespace Wushuang.Launcher.Core { public sealed record ServerEndpoint(string Host,int Port); }

using System.Buffers.Binary;
using System.Net;
using System.Net.Sockets;
using System.Reflection;
int checks=0;void C(bool ok,string why){checks++;if(!ok)throw new Exception(why);}
byte[] Wire(ushort op,int length){var b=new byte[length];BinaryPrimitives.WriteUInt16LittleEndian(b,op);return b;}
byte[] Xor(byte[] plain){var b=(byte[])plain.Clone();for(int i=4;i<b.Length;i++)b[i]^=129;return b;}
async Task<(TcpClient,TcpClient)> Pair(){var l=new TcpListener(IPAddress.Loopback,0);l.Start();var a=new TcpClient{NoDelay=true};var accept=l.AcceptTcpClientAsync();await a.ConnectAsync(IPAddress.Loopback,((IPEndPoint)l.LocalEndpoint).Port);var b=await accept;b.NoDelay=true;l.Stop();return(a,b);}
using var codec=new RsaFrameCodec();var logs=new List<string>();using var bridge=new OwnedLoginBridge(()=>Task.FromResult(new string('0',32)),logs.Add,codec,canonicalRoles:true,canonicalScene:true);
var sizes=(int[])typeof(OwnedLoginBridge).GetField("backendSizes",BindingFlags.Instance|BindingFlags.NonPublic)!.GetValue(bridge)!;
foreach(var (op,len) in new (int,int)[]{(1009,2),(118,21),(62,7),(40,2)})sizes[op]=len;
typeof(OwnedLoginBridge).GetField("backendProfile",BindingFlags.Instance|BindingFlags.NonPublic)!.SetValue(bridge,true);
C(SwvenGameplayProfile.Sizes[118]==10,"observed old118/new118 size divergence");C(SwvenGameplayProfile.Sizes[62]!=7,"old62 cannot be raw new62");C(SwvenGameplayProfile.Sizes[40]==-1,"old40 fixed vs new40 variable");
var (server,source)=await Pair();var (destination,client)=await Pair();using(server)using(source)using(destination)using(client){
 var task=(Task)typeof(OwnedLoginBridge).GetMethod("LoginDownstream",BindingFlags.Instance|BindingFlags.NonPublic)!.Invoke(bridge,new object[]{source.GetStream(),destination.GetStream()})!;
 using var input=new MemoryStream();using var expected=new MemoryStream();
 var ping=Wire(9,14);for(int i=2;i<14;i++)ping[i]=(byte)i;
 // Exercise three saved returns in the actual production downstream loop.
 for(int round=0;round<3;round++){
  var returned=Wire(1009,2);input.Write(returned);expected.Write(codec.SignFrame(12,CanonicalRoleEnvelope.Encode(returned)));
  foreach(var (op,len) in new (ushort,int)[]{(118,21),(62,7),(40,2)})input.Write(Xor(Wire(op,len)));
  input.Write(ping);expected.Write(ping);
  var list=Wire(1004,849);input.Write(Xor(list));expected.Write(codec.SignFrame(12,CanonicalRoleEnvelope.Encode(list)));
  // Repeated late world output must remain excluded even after the role list.
  input.Write(Xor(Wire(118,21)));input.Write(Xor(Wire(62,7)));input.Write(Wire(40,2));
  var accepted=Wire(1003,6);BinaryPrimitives.WriteUInt32LittleEndian(accepted.AsSpan(2),192u+(uint)round);var acceptedWire=Xor(accepted);input.Write(acceptedWire);expected.Write(acceptedWire);
  var despawn=Wire(62,7);BinaryPrimitives.WriteUInt32LittleEndian(despawn.AsSpan(2),100u);input.Write(Xor(despawn));
  C(SwvenGameplayCodec.TryDown(despawn,out var converted,out _),"normal active scene conversion remains");expected.Write(Xor(converted));
 }
 // Split writes at every 7 bytes so framing is exercised across TCP reads.
 var bytes=input.ToArray();for(int i=0;i<bytes.Length;i+=7)await server.GetStream().WriteAsync(bytes.AsMemory(i,Math.Min(7,bytes.Length-i)));
 server.Client.Shutdown(SocketShutdown.Send);try{await task.WaitAsync(TimeSpan.FromSeconds(8));throw new Exception("expected source EOF");}catch(EndOfStreamException){}
 var actual=new byte[expected.Length];using var timeout=new CancellationTokenSource(5000);await client.GetStream().ReadExactlyAsync(actual,timeout.Token);
 C(actual.AsSpan().SequenceEqual(expected.ToArray()),"byte exact stream: authentic role/list/keepalive + translated new scene, no legacy tail");
 C(client.Available==0,"no extra legacy bytes after expected frame stream");
 C(logs.Count(x=>x.StartsWith("Closed-scene legacy frame suppressed opcode=118"))==3,"each return suppresses aura tail");
 C(logs.Count(x=>x.StartsWith("Closed-scene legacy frame suppressed opcode=62"))==3,"each return suppresses despawn tail");
 C(logs.Count(x=>x.StartsWith("Closed-scene legacy frame suppressed opcode=40"))==3,"each return suppresses leave tail");
 C(logs.Count(x=>x.Contains("Sent OWNROLE1")&&x.Contains("opcode=1004"))==3,"real role lists remain active every return");
 C(logs.Count(x=>x.Contains("Real backend selection accepted"))==3,"real next selections accepted every return");
}
Console.WriteLine($"PASS {checks}: real downstream TCP loop, three saved returns, split writes, exact new-client stream; no game/remote server used.");
namespace Wushuang.Launcher.Core{public sealed record ServerEndpoint(string Host,int Port);}
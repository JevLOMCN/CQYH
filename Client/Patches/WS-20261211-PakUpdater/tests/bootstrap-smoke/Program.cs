using Wushuang.Launcher.Core;
using System.Security.Cryptography;
using System.Text;
using System.Net;
var work=Path.Combine(@"D:\1.05\compat-audit-20261210\swven-login\pak-update-20261211","bootstrap-fixture-"+Guid.NewGuid().ToString("N"));Directory.CreateDirectory(Path.Combine(work,"MMOGame/Config"));
var pak=Path.Combine(work,SwvenPakApproval.ConfigPath);File.Copy(@"D:\login-dotnet8\ClientPatch\MMOGame\Config\00000.pak",pak);
var data=Encoding.Unicode.GetBytes("仅隔离验证新增包内配置");
using var http=new HttpClient(new FixtureHttp(data));var service=new ClientUpdateService(http);var item=ClientUpdateFile.Parse($"http://fixture/a|pak:{SwvenPakApproval.ConfigPath}|tests/approved.txt|{Convert.ToHexString(MD5.HashData(data))}|plain");
var plan=await service.CheckAsync(work,new[]{item},"",null,default);await service.ApplyAsync(plan,null,default);var before=SwvenPakApproval.Hash(pak);
var runtime=await Wushuang.Launcher.SwvenBootstrap.PrepareAsync(work,Console.WriteLine,default);
if(before!=SwvenPakApproval.Hash(pak)||!SwvenPakApproval.IsApproved(work)||!File.Exists(Path.Combine(runtime,"Launcher.exe")))throw new Exception("Approved PAK overwritten/rejected");
if(Directory.EnumerateFiles(runtime,"swven_multi_tables.bin",SearchOption.AllDirectories).Any())throw new Exception("Loose key extracted");
File.Delete(Path.Combine(work,SwvenPakApproval.ReceiptPath));bool rejected=false;
try{await Wushuang.Launcher.SwvenBootstrap.PrepareAsync(work,Console.WriteLine,default);}catch(InvalidDataException){rejected=true;}
if(!rejected||before!=SwvenPakApproval.Hash(pak))throw new Exception("Unknown PAK guard failed");
Console.WriteLine("PASS approved PAK survives actual embedded bootstrap; unknown PAK rejected; key not extracted; no game/server started");
sealed class FixtureHttp(byte[] bytes):HttpMessageHandler{protected override Task<HttpResponseMessage> SendAsync(HttpRequestMessage r,CancellationToken c)=>Task.FromResult(new HttpResponseMessage(HttpStatusCode.OK){Content=new ByteArrayContent(bytes)});}

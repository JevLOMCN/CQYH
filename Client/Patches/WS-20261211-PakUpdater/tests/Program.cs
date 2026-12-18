using Wushuang.Launcher.Core;
using System.Security.Cryptography;
using System.Text;
using System.Net;
using System.IO.Compression;
using System.Text.Json;
var audit=@"D:\1.05\compat-audit-20261210\swven-login\pak-update-20261211";
var work=Path.Combine(audit,"fixtures",Guid.NewGuid().ToString("N"));Directory.CreateDirectory(work);
var source=@"D:\login-dotnet8\ClientPatch\MMOGame\Config\00000.pak";
var checks=new List<string>();void Check(bool ok,string n){if(!ok)throw new Exception(n);checks.Add(n);}
string Md(byte[] b)=>Convert.ToHexString(MD5.HashData(b));
string Fresh(){var r=Path.Combine(work,Guid.NewGuid().ToString("N"));Directory.CreateDirectory(Path.Combine(r,"MMOGame/Config"));File.Copy(source,Path.Combine(r,SwvenPakApproval.ConfigPath));return r;}
var handler=new FixtureHttp();using var http=new HttpClient(handler);var service=new ClientUpdateService(http);
ClientUpdateFile Entry(string name,byte[] bytes,string mode="plain") {var id=Guid.NewGuid().ToString("N");handler.Files["/"+id]=bytes;return ClientUpdateFile.Parse($"http://fixture/{id}|pak:{SwvenPakApproval.ConfigPath}|{name}|{Md(bytes)}|{mode}");}
async Task Rejected(Func<Task> f,string n){try{await f();}catch(Exception e)when(e is IOException or InvalidDataException or FormatException or UnauthorizedAccessException){checks.Add(n);return;}throw new Exception("Expected rejection: "+n);}
using(var original=new SwvenPakArchive(source)){
 Check(Convert.ToHexString(SHA256.HashData(original.Read("scene.txt")!))==SwvenPakApproval.SceneSha256,"protected scene digest");
 var names=Encoding.UTF8.GetString(original.Read("(listfile)")!).Split(new[]{'\r','\n'},StringSplitOptions.RemoveEmptyEntries);
 var root=Fresh();var pak=Path.Combine(root,SwvenPakApproval.ConfigPath);
 var item=SwvenPakArchive.Transform(original.Read("item.txt")!,"item.txt",false);var changed=item.Concat(Encoding.Unicode.GetBytes("\r\n")).ToArray();
 var extra=Encoding.Unicode.GetBytes("新增数据\r\n");var updates=new[]{Entry("item.txt",changed),Entry("tests/新增条目.txt",extra)};
 var plan=await service.CheckAsync(root,updates,"",null,default);Check(plan.Files.Count==2,"two entries one PAK planned");await service.ApplyAsync(plan,null,default);
 Check(SwvenPakApproval.IsApproved(root),"updated PAK approved for next bootstrap/scene launch");
 using(var updated=new SwvenPakArchive(pak)){
  Check(updated.MemberMd5("item.txt",true)==Md(changed),"plaintext encrypted and read back");Check(updated.MemberMd5("tests/新增条目.txt",true)==Md(extra),"nested Unicode new entry");
  foreach(var n in names.Where(n=>n!="item.txt"&&n!="(listfile)"&&n!="(attributes)"))Check(original.Read(n)!.AsSpan().SequenceEqual(updated.Read(n)),"unrelated unchanged: "+n);
 }
 Check((await service.CheckAsync(root,updates,"",null,default)).Files.Count==0,"no repeat download");
 var backups=Directory.GetDirectories(Path.Combine(root,".launcher-update-backups"));Check(backups.Length==1&&File.Exists(Path.Combine(backups[0],SwvenPakApproval.ConfigPath)),"one PAK backup");
 using(var json=JsonDocument.Parse(File.ReadAllText(Path.Combine(backups[0],"transaction.json"))))Check(json.RootElement.GetProperty("files").GetArrayLength()==2,"one PAK commit plus receipt");
 var cipher=SwvenPakArchive.Transform(Encoding.Unicode.GetBytes("密文输入"),"tests/cipher.txt",true);
 var cp=await service.CheckAsync(root,new[]{Entry("tests/cipher.txt",cipher,"cipher")},"",null,default);await service.ApplyAsync(cp,null,default);
 using(var updated=new SwvenPakArchive(pak))Check(updated.Read("tests/cipher.txt")!.AsSpan().SequenceEqual(cipher),"cipher not encrypted twice");
 var before=SwvenPakApproval.Hash(pak);var rp=await service.CheckAsync(root,new[]{Entry("tests/reject.txt",new byte[]{1})},"",null,default);handler.Files[new Uri(rp.Files[0].File.Url).AbsolutePath]=new byte[]{2};
 await Rejected(()=>service.ApplyAsync(rp,null,default),"bad MD5 rejected");Check(before==SwvenPakApproval.Hash(pak),"bad MD5 leaves original intact");
 var sp=await service.CheckAsync(root,new[]{Entry("scene.txt",new byte[]{1,2,3})},"",null,default);await Rejected(()=>service.ApplyAsync(sp,null,default),"incompatible scene rejected");Check(before==SwvenPakApproval.Hash(pak),"scene rejection leaves original intact");
 var dp=await service.CheckAsync(root,new[]{Entry("tests/new.txt",new byte[]{3})},"",null,default);using(var f=new FileStream(pak,FileMode.Append)){f.WriteByte(0);}
 var concurrent=SwvenPakApproval.Hash(pak);await Rejected(()=>service.ApplyAsync(dp,null,default),"concurrent change rejected");Check(concurrent==SwvenPakApproval.Hash(pak),"concurrent file preserved");Check(!SwvenPakApproval.IsApproved(root),"drift invalidates receipt");
 File.WriteAllBytes(Path.Combine(work,"sample-item.txt"),item);
}
foreach(var name in new[]{"../evil.txt","/evil.txt","(listfile)","a//b","C:/evil.txt","a/../b"})await Rejected(()=>{ClientUpdateFile.Parse($"http://fixture/file|pak:MMOGame/Config/00000.pak|{name}|{new string('0',32)}|plain");return Task.CompletedTask;},"unsafe member: "+name);
await Rejected(()=>{ClientUpdateFile.Parse($"http://fixture/file|pak:../outside.pak|item.txt|{new string('0',32)}|plain");return Task.CompletedTask;},"unsafe PAK path");
{
 var root=Fresh();var e=Entry("item.txt",new byte[]{1});await Rejected(()=>service.CheckAsync(root,new[]{e,e},"",null,default),"duplicate member");
 var loose=ClientUpdateFile.Parse($"http://fixture/pkg|MMOGame/Config|00000.pak|{new string('0',32)}");await Rejected(()=>service.CheckAsync(root,new[]{e,loose},"",null,default),"whole package/member collision");
}
{
 var root=Fresh();handler.Files["/loose"]=Encoding.UTF8.GetBytes("legacy");using var m=new MemoryStream();using(var zip=new ZipArchive(m,ZipArchiveMode.Create,true)){using var w=new StreamWriter(zip.CreateEntry("nested/file.txt").Open());w.Write("zip payload");}handler.Files["/zip"]=m.ToArray();
 var legacy=new[]{ClientUpdateFile.Parse($"http://fixture/loose|loose.txt|{Md(handler.Files["/loose"])}"),ClientUpdateFile.Parse($"http://fixture/zip|downloads|patch.zip|{Md(handler.Files["/zip"])}|data")};
 var p=await service.CheckAsync(root,legacy,"",null,default);await service.ApplyAsync(p,null,default);Check(File.ReadAllText(Path.Combine(root,"loose.txt"))=="legacy","legacy loose update");Check(File.ReadAllText(Path.Combine(root,"data/nested/file.txt"))=="zip payload","legacy ZIP update");
 var r=Fresh();var pak=Path.Combine(r,SwvenPakApproval.ConfigPath);var before=SwvenPakApproval.Hash(pak);handler.Files["/blocked"]=new byte[]{5};var block=ClientUpdateFile.Parse($"http://fixture/blocked|blocked.txt|{Md(handler.Files["/blocked"])}");
 var failure=await service.CheckAsync(r,new[]{Entry("tests/rollback.txt",new byte[]{9}),block},"",null,default);Directory.CreateDirectory(Path.Combine(r,"blocked.txt"));await Rejected(()=>service.ApplyAsync(failure,null,default),"commit failure rollback");Check(before==SwvenPakApproval.Hash(pak),"PAK restored byte for byte");Check(!File.Exists(Path.Combine(r,SwvenPakApproval.ReceiptPath)),"no stale receipt");
}
File.WriteAllText(Path.Combine(audit,"test-results.json"),JsonSerializer.Serialize(new{passed=checks.Count,work,checks,remoteTouched=false,actualClientModified=false},new JsonSerializerOptions{WriteIndented=true}));Console.WriteLine($"PASS {checks.Count} assertions; fixtures={work}");
sealed class FixtureHttp:HttpMessageHandler{public Dictionary<string,byte[]> Files=new();protected override Task<HttpResponseMessage> SendAsync(HttpRequestMessage r,CancellationToken c)=>Task.FromResult(new HttpResponseMessage(HttpStatusCode.OK){Content=new ByteArrayContent(Files[r.RequestUri!.AbsolutePath])});}

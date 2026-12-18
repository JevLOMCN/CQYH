using UELib;using UELib.Core;using Mir3DCrypto;using StormLibSharp;
using System.Text.Json;using System.Reflection;using System.Security.Cryptography;using System.Text;
var stage=@"D:/1.05/compat-audit-20261213/v59-sorcerer-hit";
var outdir=Path.Combine(stage,"candidate");Directory.CreateDirectory(outdir);
var plan=JsonDocument.Parse(File.ReadAllText(Path.Combine(stage,"hitgroup-patchplan.json")));
if(!Constants.TryLoadSwvenMultiTablesBytes(File.ReadAllBytes(@"D:/login-dotnet8/SwvenAdapter/payload/keys/swven_multi_tables.bin"),"sorcerer-hit-candidate"))throw new Exception("Existing key validation failed");
var stockArchive=@"C:/CQYH/swvenClassis/MMOGame/CookedPC/00041.pak";
string Sha(byte[] b)=>Convert.ToHexString(SHA256.HashData(b));
string FileSha(string p){using var stream=File.OpenRead(p);return Convert.ToHexString(SHA256.HashData(stream));}
byte[] Read(MpqArchive pak,string name){using var s=pak.OpenFile(name);byte[] b=new byte[s.Length];s.ReadExactly(b);return b;}
byte[] Body(UnrealPackage pkg,UExportTableItem e){byte[] body=new byte[e.SerialSize];pkg.Stream.Seek(e.SerialOffset,SeekOrigin.Begin);pkg.Stream.ReadExactly(body);return body;}
var manifests=new List<object>();var outputs=new Dictionary<string,byte[]>();int verifiedExports=0,changedExports=0;
using(var stock=new MpqArchive(stockArchive,FileAccess.Read))
foreach(var entry in plan.RootElement.GetProperty("packages").EnumerateArray()){
 string name=entry.GetProperty("package").GetString()!,member=entry.GetProperty("member").GetString()!;
 byte[] rawstock=Read(stock,member),plainstock=Crypto.Decrypt(rawstock,member);
 if(!plainstock.SequenceEqual(File.ReadAllBytes(entry.GetProperty("source_plain").GetString()!)))throw new Exception("Stock resource changed: "+member);
 using var pkg=UnrealLoader.LoadPackage(name,plainstock);pkg.InitializePackage(UnrealPackage.InitFlags.RegisterClasses|UnrealPackage.InitFlags.Construct);
 var bodies=pkg.Exports.Select(e=>Body(pkg,e)).ToArray();var oldNames=pkg.Names.Select(n=>n.Name).ToArray();
 var edits=entry.GetProperty("edits").EnumerateArray().ToDictionary(e=>e.GetProperty("export_index").GetInt32());
 foreach(var e in pkg.Exports){
  byte[] body=bodies[e.Index];
  if(edits.TryGetValue(e.Index,out var edit)){
   e.Object.BeginDeserializing();var property=e.Object.Properties.Single(p=>p.Name.ToString()=="ClientCommonAttribute");
   byte[] expected=Convert.FromHexString(edit.GetProperty("stock").GetString()!),candidate=Convert.FromHexString(edit.GetProperty("candidate").GetString()!);
   if(!property.ValueData.SequenceEqual(expected))throw new Exception("Property baseline mismatch: "+e.ObjectName);
   int begin=checked((int)(long)typeof(UDefaultProperty).GetProperty("_BeginOffset",BindingFlags.NonPublic|BindingFlags.Instance)!.GetValue(property)!);
   int value=checked((int)(long)typeof(UDefaultProperty).GetProperty("_ValueOffset",BindingFlags.NonPublic|BindingFlags.Instance)!.GetValue(property)!);
   if(!body.AsSpan(value,expected.Length).SequenceEqual(expected)||BitConverter.ToInt32(body,begin+16)!=expected.Length)throw new Exception("Property offset mismatch");
   using var ms=new MemoryStream();ms.Write(body.AsSpan(0,value));ms.Write(candidate);ms.Write(body.AsSpan(value+expected.Length));body=ms.ToArray();BitConverter.GetBytes(candidate.Length).CopyTo(body,begin+16);changedExports++;
  }
  typeof(UObject).GetField("_RawBuff",BindingFlags.NonPublic|BindingFlags.Instance)!.SetValue(e.Object,body);
  e.Object.DeserializationState=UObject.ObjectState.Errorlized;
 }
 foreach(var n in entry.GetProperty("new_names").EnumerateArray()){
  var item=new UNameTableItem{Name=n.GetString()!,Flags=pkg.Names[0].Flags};typeof(UTableItem).GetProperty("Index")!.SetValue(item,pkg.Names.Count);pkg.Names.Add(item);
 }
 byte[] candidatePlain;
 using(var stream=new UPackageStream(name)){stream.PostInit(pkg,onlyWrite:true);pkg.Serialize(stream);stream.Flush();candidatePlain=stream.ToArray();}
 using(var check=UnrealLoader.LoadPackage(name+"_check",candidatePlain)){
  check.InitializePackage(UnrealPackage.InitFlags.RegisterClasses|UnrealPackage.InitFlags.Construct);
  if(check.Exports.Count!=pkg.Exports.Count||check.Imports.Count!=pkg.Imports.Count||!check.Names.Take(oldNames.Length).Select(n=>n.Name).SequenceEqual(oldNames))throw new Exception("Package tables changed");
  for(int i=0;i<check.Exports.Count;i++){
   var a=pkg.Exports[i];var b=check.Exports[i];
   if(a.ObjectName!=b.ObjectName||a.ClassIndex!=b.ClassIndex||a.OuterIndex!=b.OuterIndex||a.ArchetypeIndex!=b.ArchetypeIndex)throw new Exception("Export identity changed");
   var intended=(byte[])typeof(UObject).GetField("_RawBuff",BindingFlags.NonPublic|BindingFlags.Instance)!.GetValue(a.Object)!;
   if(!Body(check,b).SequenceEqual(intended))throw new Exception("Export roundtrip mismatch: "+b.ObjectName);
   if(!edits.ContainsKey(i)&&!intended.SequenceEqual(bodies[i]))throw new Exception("Unselected export changed");verifiedExports++;
  }
 }
 byte[] candidateRaw=Crypto.Encrypt(candidatePlain,member,rawstock);
 if(!Crypto.Decrypt(candidateRaw,member).SequenceEqual(candidatePlain))throw new Exception("Cipher roundtrip mismatch");
 string path=Path.Combine(outdir,name+".upk.cipher"),plainPath=Path.Combine(outdir,name+".upk");File.WriteAllBytes(path,candidateRaw);File.WriteAllBytes(plainPath,candidatePlain);outputs[member]=candidateRaw;
 manifests.Add(new{archive="MMOGame/CookedPC/00041.pak",member,rawstock_sha256=Sha(rawstock),rawnew_sha256=Sha(candidateRaw),stock_plain_sha256=Sha(plainstock),candidate_plain_sha256=Sha(candidatePlain),candidate=path,candidate_plain=plainPath,modified_templates=edits.Count,stock_bytes=rawstock.Length,candidate_bytes=candidateRaw.Length});
 Console.WriteLine(name+" templates="+edits.Count+" exports="+pkg.Exports.Count);
}
var candidateArchive=Path.Combine(outdir,"00041.sorcerer-hit.pak");File.Copy(stockArchive,candidateArchive,true);
using(var pak=new MpqArchive(candidateArchive,FileAccess.ReadWrite))foreach(var entry in outputs)pak.FileCreateFile(entry.Key,0x80000200u,entry.Value);
int keptMembers=0;using(var stock=new MpqArchive(stockArchive,FileAccess.Read))using(var check=new MpqArchive(candidateArchive,FileAccess.Read)){
 var names=Encoding.UTF8.GetString(Read(stock,"(listfile)")).Split(new[]{'\r','\n'},StringSplitOptions.RemoveEmptyEntries);
 foreach(string name in names){byte[] expected=outputs.TryGetValue(name,out var replacement)?replacement:Read(stock,name);if(!Read(check,name).SequenceEqual(expected))throw new Exception("PAK member mismatch: "+name);if(!outputs.ContainsKey(name))keptMembers++;}
}
var result=new{source_archive=stockArchive,source_archive_sha256=FileSha(stockArchive),candidate_archive=candidateArchive,candidate_archive_sha256=FileSha(candidateArchive),members=manifests,verified_exports=verifiedExports,modified_templates=changedExports,unchanged_archive_members=keptMembers,gui_verified=false,deployed=false};
File.WriteAllText(Path.Combine(stage,"HITGROUP_CANDIDATE_MANIFEST.json"),JsonSerializer.Serialize(result,new JsonSerializerOptions{WriteIndented=true}));Console.WriteLine("Candidate verified: "+changedExports+" templates, "+verifiedExports+" exports, "+keptMembers+" untouched members.");

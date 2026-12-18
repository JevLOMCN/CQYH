using Wushuang.Launcher.Core;
using System.Text;
using System.Text.Json;
using System.Security.Cryptography;
if(args.Length is <2 or >3)throw new ArgumentException("ResourceExport <client-root> <new-output> [--world]");
bool fullWorld=args.Length==3&&args[2]=="--world";
var root=Path.GetFullPath(args[0]);var output=Path.GetFullPath(args[1]);
if(Directory.Exists(output))throw new IOException("Use a new output directory; preserve prior evidence.");
Directory.CreateDirectory(output);var target=Path.Combine(output,"config");Directory.CreateDirectory(target);
var records=new List<object>();var resources=new List<object>();var world=new List<object>();
string Hash(byte[] b)=>Convert.ToHexString(SHA256.HashData(b));
var config=Path.Combine(root,"MMOGame/Config/00000.pak");var configBefore=SwvenPakApproval.Hash(config);
using(var a=new SwvenPakArchive(config)){
 var names=Encoding.UTF8.GetString(a.Read("(listfile)")!).Split(new[]{'\r','\n'},StringSplitOptions.RemoveEmptyEntries);
 foreach(var name in names){
  if(name.StartsWith('('))continue;var normalized=SwvenPakArchive.EntryName(name);
  var raw=a.Read(normalized)??throw new InvalidDataException(name);var plain=SwvenPakArchive.Transform(raw,normalized,false);
  var path=Path.Combine(target,normalized.Replace('\\',Path.DirectorySeparatorChar));
  Directory.CreateDirectory(Path.GetDirectoryName(path)!);File.WriteAllBytes(path,plain);
  records.Add(new{name,bytes=plain.Length,cipherSha256=Hash(raw),plainSha256=Hash(plain)});
 }
}
foreach(var folder in new[]{"MMOGame/CookedPC","MMOGame/Localization"}){
 var directory=Path.Combine(root,folder);if(!Directory.Exists(directory))continue;
 foreach(var path in Directory.EnumerateFiles(directory,"*.pak",SearchOption.AllDirectories)){
  using var a=new SwvenPakArchive(path);var raw=a.Read("(listfile)");
  var names=raw is null?Array.Empty<string>():Encoding.UTF8.GetString(raw).Split(new[]{'\r','\n'},StringSplitOptions.RemoveEmptyEntries);
  resources.Add(new{pak=Path.GetRelativePath(root,path),bytes=new FileInfo(path).Length,members=names});
  foreach(var member in names.Where(n=>(n.StartsWith("MapsGlobalInfo\\",StringComparison.OrdinalIgnoreCase)
      && (fullWorld||n.EndsWith(".teleport",StringComparison.OrdinalIgnoreCase)||n.EndsWith("GlobalMapsInfos.upk",StringComparison.OrdinalIgnoreCase)))
      ||(fullWorld&&n.StartsWith("scene\\",StringComparison.OrdinalIgnoreCase)))){
   var rawMember=a.Read(SwvenPakArchive.EntryName(member))??throw new InvalidDataException(member);
   var ext=Path.GetExtension(member).ToLowerInvariant();var decoded=rawMember;var mode="raw";
   // Editor XML and native SCN/PHX are not UE packages. Confirm binary versions before decoding.
   if(ext==".upk"||ext==".nav") {decoded=SwvenPakArchive.Transform(rawMember,member,false);mode="multi-table5";}
   if(ext is ".phx" or ".scn"){
    var expected=ext==".phx"?10u:12u;var rawVersion=rawMember.Length>=8?BitConverter.ToUInt32(rawMember,4):0u;
    var alternative=SwvenPakArchive.Transform(rawMember,member,false);
    bool expectedHeader=alternative.Length>=8&&(ext==".phx"?BitConverter.ToUInt32(alternative)==0x70687978u:BitConverter.ToUInt32(alternative)==0x7363656eu);
    if(rawVersion!=expected&&expectedHeader){decoded=alternative;mode="multi-table5-header-verified";}
   }
   var destination=fullWorld?Path.Combine(output,"native-world",SwvenPakArchive.EntryName(member).Replace('\\',Path.DirectorySeparatorChar))
       :Path.Combine(output,"world-resources",Path.GetFileName(member.Replace('\\','/')));
   Directory.CreateDirectory(Path.GetDirectoryName(destination)!);
   if(File.Exists(destination)&&!File.ReadAllBytes(destination).AsSpan().SequenceEqual(decoded))throw new InvalidDataException("Conflicting world resource: "+member);
   File.WriteAllBytes(destination,decoded);
   world.Add(new{pak=Path.GetRelativePath(root,path),member,bytes=decoded.Length,mode,plainSha256=Hash(decoded),rawSha256=Hash(rawMember)});
  }
 }
}
if(SwvenPakApproval.Hash(config)!=configBefore)throw new IOException("Client config changed during export.");
File.WriteAllText(Path.Combine(output,"resource-inventory.json"),JsonSerializer.Serialize(new{client=root,configSha256=configBefore,configEntries=records.Count,config=records,paks=resources,world,clientModified=false},new JsonSerializerOptions{WriteIndented=true}));
Console.WriteLine($"Exported {records.Count} configuration entries; indexed {resources.Count} resource PAKs; client unchanged.");

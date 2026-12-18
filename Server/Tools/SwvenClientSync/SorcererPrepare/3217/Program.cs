using UELib;using UELib.Core;using Mir3DCrypto;using StormLibSharp;using System.Reflection;using System.Security.Cryptography;using System.Text;using System.Text.Json;
var root=@"D:/1.05/compat-audit-20261213/v63-sorcerer-3217";Directory.CreateDirectory(root);
const string member=@"MMOContent\06_Ability\01_Players\07_Sorcerer\3217_CQ_PrimaryDemonMissile.upk";
if(!Constants.TryLoadSwvenMultiTablesBytes(File.ReadAllBytes(@"D:/login-dotnet8/SwvenAdapter/payload/keys/swven_multi_tables.bin"),"v63-sorcerer"))throw new Exception("Key validation failed");
byte[] raw;using(var pak=new MpqArchive(@"D:/1.05/compat-audit-20261213/v63-sorcerer/candidate/00041.sorcerer-client-first.pak",FileAccess.Read)){using var s=pak.OpenFile(member);raw=new byte[s.Length];s.ReadExactly(raw);}
string Sha(byte[] b)=>Convert.ToHexString(SHA256.HashData(b));string FileSha(string file){using var s=File.OpenRead(file);return Convert.ToHexString(SHA256.HashData(s));}
byte[] Read(MpqArchive pak,string file){using var s=pak.OpenFile(file);byte[] bytes=new byte[s.Length];s.ReadExactly(bytes);return bytes;}
byte[] Body(UnrealPackage p,UExportTableItem e){byte[] bytes=new byte[e.SerialSize];p.Stream.Seek(e.SerialOffset,SeekOrigin.Begin);p.Stream.ReadExactly(bytes);return bytes;}
var archive=@"D:/1.05/compat-audit-20261213/v63-sorcerer/candidate/00041.sorcerer-client-first.pak";var archiveHash=FileSha(archive);
if(archiveHash!="784F5988B75342F7C70B139D6138A2C46D40596E6ED0C5C13A3140C93ABCFE08")throw new Exception("Live archive baseline changed");
var plain=Crypto.Decrypt(raw,member);File.WriteAllBytes(Path.Combine(root,"3201.stock.upk"),plain);
using var p=UnrealLoader.LoadPackage("3217_CQ_PrimaryDemonMissile",plain);p.InitializePackage(UnrealPackage.InitFlags.RegisterClasses|UnrealPackage.InitFlags.Construct);
var selected=p.Exports.Single(e=>e.ObjectName.ToString()=="3217_noRune"&&e.ClassName.ToString()=="MMOAbility");selected.Object.BeginDeserializing();
var prop=selected.Object.Properties.Single(x=>x.Name.ToString()=="bClientPlayFirst");
if(prop.Decompile()!="bClientPlayFirst=true"||prop.ValueData?.Length!=1||prop.ValueData[0]!=1)throw new Exception("Expected explicit true baseline");
int begin=(int)(long)typeof(UDefaultProperty).GetProperty("_BeginOffset",BindingFlags.NonPublic|BindingFlags.Instance)!.GetValue(prop)!;
int value=(int)(long)typeof(UDefaultProperty).GetProperty("_ValueOffset",BindingFlags.NonPublic|BindingFlags.Instance)!.GetValue(prop)!;
if(value-begin!=25)throw new Exception("Unexpected BoolProperty tag layout");
int offset=selected.SerialOffset+value-1;if(plain[offset]!=1)throw new Exception("Boolean serialized position mismatch");
var changed=(byte[])plain.Clone();changed[offset]=0;
var output=Path.Combine(root,"candidate");Directory.CreateDirectory(output);
var rawnew=Crypto.Encrypt(changed,member,raw);if(!Crypto.Decrypt(rawnew,member).SequenceEqual(changed))throw new Exception("Cipher roundtrip mismatch");
var oldBodies=p.Exports.Select(e=>Body(p,e)).ToArray();var semantic=new List<object>();int checkedProps=0;
using(var q=UnrealLoader.LoadPackage("3217_CQ_PrimaryDemonMissile_check",changed)){
 q.InitializePackage(UnrealPackage.InitFlags.RegisterClasses|UnrealPackage.InitFlags.Construct);
 if(q.Exports.Count!=p.Exports.Count||q.Imports.Count!=p.Imports.Count||!q.Names.Select(n=>n.Name).SequenceEqual(p.Names.Select(n=>n.Name)))throw new Exception("Package table changed");
 for(int i=0;i<p.Exports.Count;++i){var a=p.Exports[i];var b=q.Exports[i];var expected=(byte[])oldBodies[i].Clone();if(a==selected)expected[value-1]=0;
  if(a.ObjectName!=b.ObjectName||a.ClassIndex!=b.ClassIndex||a.OuterIndex!=b.OuterIndex||a.ArchetypeIndex!=b.ArchetypeIndex||a.SerialOffset!=b.SerialOffset||a.SerialSize!=b.SerialSize||!Body(q,b).SequenceEqual(expected))throw new Exception("Unexpected export mutation "+i);
  a.Object.BeginDeserializing();b.Object.BeginDeserializing();
  if(a.Object.Properties.Count!=b.Object.Properties.Count)throw new Exception("Property count changed");
  for(int j=0;j<a.Object.Properties.Count;j++){var x=a.Object.Properties[j];var y=b.Object.Properties[j];checkedProps++;
   if(a==selected&&x.Name.ToString()=="bClientPlayFirst"){if(y.Decompile()!="bClientPlayFirst=false"||!y.ValueData.SequenceEqual(new byte[]{0}))throw new Exception("False override did not parse");}
   else if(x.Name!=y.Name||!x.ValueData.SequenceEqual(y.ValueData))throw new Exception("Other property changed "+a.ObjectName+"."+x.Name);
  }
  if(a.ClassName.ToString() is "MMOAbility" or "AbilityAnimationComponent")semantic.Add(new{index=a.Index,name=a.ObjectName.ToString(),cls=a.ClassName.ToString(),outer=a.Object.Outer?.Name.ToString(),properties=b.Object.Properties.Select(x=>new{name=x.Name.ToString(),data=Convert.ToHexString(x.ValueData??[]),text=x.Decompile()}).ToArray()});
 }
}
if(plain.Zip(changed).Count(x=>x.First!=x.Second)!=1||raw.Zip(rawnew).Count(x=>x.First!=x.Second)!=1||raw.Length!=rawnew.Length)throw new Exception("Not exactly one byte in plain/cipher");
var candidate=Path.Combine(output,"3217_CQ_PrimaryDemonMissile.upk.cipher");File.WriteAllBytes(candidate,rawnew);var plainfile=Path.Combine(output,"3217_CQ_PrimaryDemonMissile.upk");File.WriteAllBytes(plainfile,changed);
var candidateArchive=Path.Combine(output,"00041.sorcerer-client-first-both.pak");File.Copy(archive,candidateArchive,true);using(var pak=new MpqArchive(candidateArchive,FileAccess.ReadWrite))pak.FileCreateFile(member,0x80000200u,rawnew);
int kept=0;using(var stock=new MpqArchive(archive,FileAccess.Read))using(var check=new MpqArchive(candidateArchive,FileAccess.Read)){
 var names=Encoding.UTF8.GetString(Read(stock,"(listfile)")).Split(new[]{'\r','\n'},StringSplitOptions.RemoveEmptyEntries);
 foreach(var n in names){if(!Read(check,n).SequenceEqual(n.Equals(member,StringComparison.OrdinalIgnoreCase)?rawnew:Read(stock,n)))throw new Exception("PAK member changed "+n);if(!n.Equals(member,StringComparison.OrdinalIgnoreCase))kept++;}
 if(!Read(check,member).SequenceEqual(rawnew))throw new Exception("Target readback mismatch");
}
var manifest=new{source_archive=archive,source_archive_sha256=archiveHash,candidate_archive=candidateArchive,candidate_archive_sha256=FileSha(candidateArchive),
 members=new[]{new{archive="MMOGame/CookedPC/00041.pak",member,rawstock_sha256=Sha(raw),rawnew_sha256=Sha(rawnew),candidate,stock_plain_sha256=Sha(plain),candidate_plain_sha256=Sha(changed),candidate_plain=plainfile}},
 edit=new{export_index=selected.Index,export_name=selected.ObjectName.ToString(),property="bClientPlayFirst",old=true,@new=false,plain_offset=offset,plain_changed_bytes=1,cipher_changed_bytes=1},verified_exports=p.Exports.Count,verified_properties=checkedProps,unchanged_archive_members=kept,
 invariants=new[]{"All names/imports/export identity, serial offsets and sizes identical","All non-target raw exports identical","All non-target property values identical","Damage/CD/attack count/components/animations/rune branches preserved","Previous v59 hit groups and v60 AnimSet package untouched"},
 gui_verified=false,deployed=false};
File.WriteAllText(Path.Combine(root,"SORCERER_CANDIDATE_MANIFEST.json"),JsonSerializer.Serialize(manifest,new JsonSerializerOptions{WriteIndented=true}));
File.WriteAllText(Path.Combine(root,"SEMANTIC_READBACK.json"),JsonSerializer.Serialize(semantic,new JsonSerializerOptions{WriteIndented=true}));
Console.WriteLine($"PASS exports={p.Exports.Count} properties={checkedProps} unchangedPAK={kept} single-byte=0x{offset:X} rawnew={Sha(rawnew)} pak={FileSha(candidateArchive)}");

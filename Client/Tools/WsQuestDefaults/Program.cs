using UELib.Core;
using UELib.Core.Types;
using UELib;
using System.Reflection;
using System.Security.Cryptography;
using System.Text.Json;
var source=args[0];var output=args[1];Directory.CreateDirectory(output);
var raw=File.ReadAllBytes(source);var table=File.ReadAllBytes(@"D:\WSCY\CQYH_无双\login-dotnet8\Wushuang.Launcher.Core\Resources\Wushuang.Launcher.ClientProfile.decoder.bin");
var plain=(byte[])raw.Clone();bool encrypted=BitConverter.ToUInt32(raw,0)!=0x9e2a83c1;
if(encrypted)for(int i=0;i<plain.Length;i++)plain[i]=table[plain[i]*256+(i&255)];
var pkg=UnrealLoader.LoadPackage("MMOGame",plain);pkg.InitializePackage(UnrealPackage.InitFlags.RegisterClasses|UnrealPackage.InitFlags.Construct);
var e=pkg.Exports.Single(x=>x.ObjectName.ToString()=="Default__Quest");e.Object.BeginDeserializing();
var prop=e.Object.Properties.Single(x=>x.Name.ToString()=="CheckClassVar");var value=prop.ValueData!;
if(BitConverter.ToInt32(value)!=6||(value.Length-4)%6!=0)throw new Exception("not six equal elements");
int stride=(value.Length-4)/6;for(int j=1;j<6;j++)if(!value.AsSpan(4,stride).SequenceEqual(value.AsSpan(4+j*stride,stride)))throw new Exception("nonidentical defaults");
var data=pkg.Stream.ToArray();File.WriteAllBytes(Path.Combine(output,"MMOGame.decompressed-before.u"),data);
int start=e.SerialOffset,end=start+e.SerialSize,at=-1;
for(int i=start;i+value.Length<=end;i++)if(data.AsSpan(i,value.Length).SequenceEqual(value)){if(at!=-1)throw new Exception("ambiguous property");at=i;}
if(at<0||BitConverter.ToInt32(data,at-8)!=value.Length)throw new Exception("property header not found");
var replacement=new byte[value.Length+stride];value.CopyTo(replacement,0);BitConverter.GetBytes(7).CopyTo(replacement,0);value.AsSpan(4,stride).CopyTo(replacement.AsSpan(value.Length));
var serial=new byte[e.SerialSize+stride];data.AsSpan(start,at-start).CopyTo(serial);replacement.CopyTo(serial,at-start);data.AsSpan(at+value.Length,end-at-value.Length).CopyTo(serial.AsSpan(at-start+replacement.Length));BitConverter.GetBytes(replacement.Length).CopyTo(serial,at-start-8);
// Keep every existing export offset and payload, and append only the relocated CDO.
var patched=new byte[data.Length+serial.Length];data.CopyTo(patched,0);serial.CopyTo(patched,data.Length);
var needle=BitConverter.GetBytes(e.SerialSize).Concat(BitConverter.GetBytes(e.SerialOffset)).ToArray();int meta=-1;
for(int i=(int)e.Offset;i+8<=e.Offset+e.Size;i++)if(data.AsSpan(i,8).SequenceEqual(needle)){if(meta!=-1)throw new Exception("ambiguous serial metadata");meta=i;}
if(meta<0)throw new Exception("serial metadata missing");BitConverter.GetBytes(serial.Length).CopyTo(patched,meta);BitConverter.GetBytes(data.Length).CopyTo(patched,meta+4);
// Rewrite only the summary prefix with original offsets and original header size.
using var stream=new UPackageStream("header");stream.PostInit(pkg,onlyWrite:true);stream.Write(UnrealPackage.Signature);stream.Write((int)(pkg.Version&0xffff)|(pkg.LicenseeVersion<<16));stream.Write(pkg.HeaderSize);stream.Write(pkg.Group??string.Empty);stream.Write((uint)pkg.PackageFlags&~0x06000000u);pkg.Summary.Serialize(stream);stream.Write(pkg.GUID);pkg.Generations.Serialize<UGenerationTableItem>(stream);stream.Write(pkg.EngineVersion);stream.Write(pkg.CookerVersion);stream.Write(0u);stream.Write(0);stream.Write(pkg.PackageSource);stream.WriteArray(pkg.AdditionalPackagesToCook);
var tex=(UArray<UTextureInfo>)typeof(UnrealPackage).GetField("_Textures",BindingFlags.NonPublic|BindingFlags.Instance)!.GetValue(pkg)!;stream.WriteArray(tex);
var header=stream.ToArray();Console.WriteLine($"header {header.Length} position {stream.Position} names {pkg.Summary.NamesOffset} headersize {pkg.HeaderSize}");if(header.Length>pkg.Summary.NamesOffset)throw new Exception("header overlaps names");header.CopyTo(patched,0);
var verify=UnrealLoader.LoadPackage("MMOGameVerify",patched);verify.InitializePackage(UnrealPackage.InitFlags.RegisterClasses|UnrealPackage.InitFlags.Construct);
if(verify.Exports.Count!=pkg.Exports.Count||verify.Names.Count!=pkg.Names.Count||verify.Imports.Count!=pkg.Imports.Count)throw new Exception("table count changed");
int unchanged=0;for(int i=0;i<pkg.Exports.Count;i++){var before=pkg.Exports[i];var after=verify.Exports[i];if(before==e)continue;if(before.SerialOffset!=after.SerialOffset||before.SerialSize!=after.SerialSize||!data.AsSpan(before.SerialOffset,before.SerialSize).SequenceEqual(patched.AsSpan(after.SerialOffset,after.SerialSize)))throw new Exception("other export changed: "+i);unchanged++;}
var ve=verify.Exports.Single(x=>x.ObjectName.ToString()=="Default__Quest");ve.Object.BeginDeserializing();var vp=ve.Object.Properties.Single(x=>x.Name.ToString()=="CheckClassVar");if(!vp.ValueData!.SequenceEqual(replacement))throw new Exception("target verification failed");
var oldProps=e.Object.Properties.ToDictionary(x=>x.Name.ToString(),x=>x.ValueData);foreach(var p in ve.Object.Properties)if(p.Name.ToString()!="CheckClassVar"&&!(p.ValueData??[]).SequenceEqual(oldProps[p.Name.ToString()]??[]))throw new Exception("other CDO property changed");
File.WriteAllBytes(Path.Combine(output,"MMOGame.patched.plain.u"),patched);
var encoded=new byte[patched.Length];if(encrypted){var enc=new byte[65536];for(int col=0;col<256;col++)for(int b=0;b<256;b++)enc[table[b*256+col]*256+col]=(byte)b;for(int i=0;i<patched.Length;i++)encoded[i]=enc[patched[i]*256+(i&255)];for(int i=0;i<encoded.Length;i++)if(table[encoded[i]*256+(i&255)]!=patched[i])throw new Exception("roundtrip");}else encoded=patched;
File.WriteAllBytes(Path.Combine(output,"MMOGame.u"),encoded);
var report=new{source,sourceSha256=Convert.ToHexString(SHA256.HashData(raw)),candidateSha256=Convert.ToHexString(SHA256.HashData(encoded)),sourceBytes=raw.Length,decompressedBytes=data.Length,candidateBytes=encoded.Length,target="Default__Quest.CheckClassVar",beforeCount=6,afterCount=7,elementBytes=stride,oldSerialOffset=e.SerialOffset,newSerialOffset=data.Length,oldSerialSize=e.SerialSize,newSerialSize=serial.Length,exportMetadataOffset=meta,unchangedOtherExports=unchanged,summaryPrefixBytes=header.Length,compressionFlags=verify.CompressionFlags.ToString(),roundtrip=true,originalSixElementsPreserved=true,otherCdoPropertiesPreserved=true};File.WriteAllText(Path.Combine(output,"manifest.json"),JsonSerializer.Serialize(report,new JsonSerializerOptions{WriteIndented=true}));Console.WriteLine(JsonSerializer.Serialize(report));

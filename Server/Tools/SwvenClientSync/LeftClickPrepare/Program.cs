using UELib;using UELib.Core;using Mir3DCrypto;using StormLibSharp;using System.Text.Json;using System.Text;using System.Text.RegularExpressions;using System.Security.Cryptography;
var output=@"D:/1.05/compat-audit-20261213/seven-class-leftclick-audit";
if(!Constants.TryLoadSwvenMultiTablesBytes(File.ReadAllBytes(@"D:/login-dotnet8/SwvenAdapter/payload/keys/swven_multi_tables.bin"),"seven-class-leftclick-audit"))throw new Exception("Key validation failed");
byte[] Read(MpqArchive p,string n){using var s=p.OpenFile(n);byte[] b=new byte[s.Length];s.ReadExactly(b);return b;}
if(args.Contains("--gender-check")){
 const string old=@"D:/1.05/compat-audit-20261213/sorcerer-broken-weapon";using var spec=JsonDocument.Parse(File.ReadAllText(Path.Combine(old,"ANIMSET_CANDIDATE_MANIFEST.json")));
 using var anim=new MpqArchive(@"C:/CQYH/swvenClassis/MMOGame/CookedPC/00025.pak",FileAccess.Read);var results=new List<object>();
 foreach(var item in spec.RootElement.GetProperty("members").EnumerateArray()){
  var member=item.GetProperty("member").GetString()!;var sha=Convert.ToHexString(SHA256.HashData(Read(anim,member)));
  if(sha!=item.GetProperty("rawnew_sha256").GetString())throw new Exception("Live gender animation baseline differs "+member);
  var pp=item.GetProperty("candidate_plain").GetString()!;var ph=Convert.ToHexString(SHA256.HashData(File.ReadAllBytes(pp)));
  if(ph!=item.GetProperty("candidate_plain_sha256").GetString())throw new Exception("Verified decoded animation differs "+member);
  results.Add(new{member,live_raw_sha256=sha,plain_sha256=ph,source_json=Path.Combine(old,"candidate-assets",Path.GetFileNameWithoutExtension(member.Replace('\\','/'))+".json")});
 }
 File.WriteAllText(Path.Combine(output,"LIVE_GENDER_INPUTS.json"),JsonSerializer.Serialize(results,new JsonSerializerOptions{WriteIndented=true}));Console.WriteLine("PASS live male/female animation members match deployed verified v60 references");return;
}
if(args.Contains("--schema")){
 using var pkg=UnrealLoader.LoadPackage("MMOGame",File.ReadAllBytes(@"D:/1.05/compat-audit-20261210/swven-login/mirg-decoder/MMOGame.readonly.u"));pkg.InitializePackage(UnrealPackage.InitFlags.RegisterClasses|UnrealPackage.InitFlags.Construct);
 using var w=new StreamWriter(Path.Combine(output,"SWITCH_SCHEMA.txt"));
 foreach(var e in pkg.Exports){if(e.ClassName.ToString()=="TextBuffer"&&e.Object.Outer?.Name.ToString() is "MMOActor" or "MMOPlayerController"){e.Object.BeginDeserializing();File.WriteAllText(Path.Combine(output,e.Object.Outer!.Name+".uc"),((UTextBuffer)e.Object).ScriptText);}}
 foreach(var e in pkg.Exports){var n=e.ObjectName.ToString();if(!n.Contains("Switch",StringComparison.OrdinalIgnoreCase)&&!n.Contains("NormalAttack",StringComparison.OrdinalIgnoreCase)&&!n.Contains("Cond",StringComparison.OrdinalIgnoreCase)&&!n.Contains("Replace",StringComparison.OrdinalIgnoreCase))continue;w.WriteLine(e.ClassName+" "+e.Object.GetOuterGroup()+"."+n);}
 return;
}
if(args.Contains("--catalog")){
 using(var config=new MpqArchive(@"C:/CQYH/swvenClassis/MMOGame/Config/00000.pak",FileAccess.Read)){
  var nn=Encoding.UTF8.GetString(Read(config,"(listfile)")).Split(new[]{'\r','\n'},StringSplitOptions.RemoveEmptyEntries);
  File.WriteAllLines(Path.Combine(output,"CONFIG_MEMBERS.txt"),nn);
  foreach(var n in nn.Where(x=>x.Contains("switch",StringComparison.OrdinalIgnoreCase)||x.Contains("class",StringComparison.OrdinalIgnoreCase)||x.Contains("normal",StringComparison.OrdinalIgnoreCase))){var b=Crypto.Decrypt(Read(config,n),n);File.WriteAllBytes(Path.Combine(output,"config-"+Path.GetFileName(n)),b);Console.WriteLine("CONFIG "+n);}
 }
 using var w=new StreamWriter(Path.Combine(output,"CONDITION_PACKAGE_MEMBERS.txt"));
 foreach(var archive in Directory.GetFiles(@"C:/CQYH/swvenClassis/MMOGame/CookedPC","*.pak")){
  using var pak2=new MpqArchive(archive,FileAccess.Read);var nn=Encoding.UTF8.GetString(Read(pak2,"(listfile)")).Split(new[]{'\r','\n'},StringSplitOptions.RemoveEmptyEntries);
  foreach(var n in nn.Where(x=>x.Contains("switch",StringComparison.OrdinalIgnoreCase)||x.Contains("condition",StringComparison.OrdinalIgnoreCase)))w.WriteLine(archive+" | "+n);
 }return;
}
using var pak=new MpqArchive(@"C:/CQYH/swvenClassis/MMOGame/CookedPC/00041.pak",FileAccess.Read);
var names=Encoding.UTF8.GetString(Read(pak,"(listfile)")).Split(new[]{'\r','\n'},StringSplitOptions.RemoveEmptyEntries);
var members=names.Where(n=>n.Contains(@"\01_Players\",StringComparison.OrdinalIgnoreCase)&&n.EndsWith(".upk",StringComparison.OrdinalIgnoreCase)).ToArray();
var rows=new List<object>();var errors=new List<object>();var conditions=new List<object>();var classes=new SortedSet<string>();int done=0;
foreach(var member in members){
 try{
  var raw=Read(pak,member);var plain=Crypto.Decrypt(raw,member);if(BitConverter.ToUInt32(plain)!=0x9e2a83c1)throw new Exception("UPK magic");
  using var p=UnrealLoader.LoadPackage(Path.GetFileNameWithoutExtension(member.Replace('\\','/')),plain);p.InitializePackage(UnrealPackage.InitFlags.RegisterClasses|UnrealPackage.InitFlags.Construct);
  foreach(var e in p.Exports){classes.Add(e.ClassName.ToString());if(e.ClassName.ToString().Contains("Cond")||e.ObjectName.ToString().Contains("CondSwitch")){e.Object.BeginDeserializing();conditions.Add(new{member,cls=e.ClassName.ToString(),name=e.ObjectName.ToString(),properties=e.Object.Properties.Select(x=>new{name=x.Name.ToString(),data=Convert.ToHexString(x.ValueData??[]),text=x.Decompile()}).ToArray()});}if(e.ClassName.ToString()!="MMOAbility")continue;var ob=e.Object;ob.BeginDeserializing();
   var props=ob.Properties.Select(x=>new{name=x.Name.ToString(),data=Convert.ToHexString(x.ValueData??[]),text=x.Decompile()}).ToArray();
   var common=props.FirstOrDefault(x=>x.name=="SpellCommonAttribute")?.text??"";var client=props.FirstOrDefault(x=>x.name=="ClientCommonAttribute")?.text??"";
   int Number(string name,int fallback=0){var m=Regex.Match(common,@"(?:\(|,)"+name+@"=(\d+)");return m.Success?int.Parse(m.Groups[1].Value):fallback;}
   rows.Add(new{member,raw_sha256=Convert.ToHexString(SHA256.HashData(raw)),export_index=e.Index,name=e.ObjectName.ToString(),archetype=e.ArchetypeIndex,id=Number("ID"),level=Number("Level"),rune=Number("RuneSlot"),
    explicitClientFirst=props.FirstOrDefault(x=>x.name=="bClientPlayFirst")?.data,common,client,runeSlotID=Number("RuneSlotID"),
    direct_flags=props.Where(x=>x.name.StartsWith("bClient")||x.name.Contains("Switch")||x.name.Contains("Animation")).ToArray()});
  }
 }catch(Exception ex){errors.Add(new{member,error=ex.GetType().Name+": "+ex.Message});}
 if(++done%10==0)Console.WriteLine($"Read {done}/{members.Length}");
}
File.WriteAllText(Path.Combine(output,"ALL_PLAYER_ABILITIES.json"),JsonSerializer.Serialize(new{packages=members.Length,rows,errors,conditions,classes},new JsonSerializerOptions{WriteIndented=true}));
Console.WriteLine($"FINAL packages={members.Length} rows={rows.Count} errors={errors.Count}");

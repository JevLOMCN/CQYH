using Mir3DCrypto;using StormLibSharp;using System.Text;using System.Security.Cryptography;using System.Text.Json;
var root=@"D:/1.05/compat-audit-20261213/v69-privilege-ui";var dir=Path.Combine(root,"candidate");
if(!Constants.TryLoadSwvenMultiTablesBytes(File.ReadAllBytes(@"D:/login-dotnet8/SwvenAdapter/payload/keys/swven_multi_tables.bin"),"v69-supreme-ui-pack"))throw new Exception("Key validation failed");
string Sha(byte[] b)=>Convert.ToHexString(SHA256.HashData(b));string FileSha(string path){using var f=File.OpenRead(path);return Convert.ToHexString(SHA256.HashData(f));}
byte[] Read(MpqArchive a,string n){using var f=a.OpenFile(n);var b=new byte[f.Length];f.ReadExactly(b);return b;}
using var plan=JsonDocument.Parse(File.ReadAllBytes(Path.Combine(root,"PLAIN_PATCH_PLAN.json")));var entries=new List<object>();var archives=new List<object>();
foreach(var group in plan.RootElement.EnumerateArray().GroupBy(x=>x.GetProperty("archive").GetString()!)){
 var source=Path.Combine(@"C:/CQYH/swvenClassis",group.Key);var candidate=Path.Combine(dir,group.Key.Contains("Localization")?"00000.localization.privilege-ui.pak":group.Key.Contains("CookedPC")?"00042.privilege-ui.pak":"00000.config.privilege-ui.pak");File.Copy(source,candidate,true);var expected=new Dictionary<string,byte[]>(StringComparer.OrdinalIgnoreCase);
 using(var stock=new MpqArchive(source,FileAccess.Read))using(var dest=new MpqArchive(candidate,FileAccess.ReadWrite))foreach(var row in group){
  var member=row.GetProperty("member").GetString()!;var file=row.TryGetProperty("candidate_file",out var f)?f.GetString()!:member;var raw=Read(stock,member);var plain=Crypto.Decrypt(raw,member);var changed=File.ReadAllBytes(Path.Combine(dir,file));
  if(!plain.SequenceEqual(File.ReadAllBytes(Path.Combine(dir,file+".stock")))||Sha(plain)!=row.GetProperty("stock_plain_sha256").GetString()||Sha(changed)!=row.GetProperty("candidate_plain_sha256").GetString())throw new Exception("Stale source or candidate: "+member);
  var cipher=Crypto.Encrypt(changed,member,raw);if(!Crypto.Decrypt(cipher,member).SequenceEqual(changed))throw new Exception("Cipher readback mismatch");var cipherPath=Path.Combine(dir,file+".cipher");File.WriteAllBytes(cipherPath,cipher);dest.FileCreateFile(member,0x80000200u,cipher);expected[member]=cipher;
  entries.Add(new{archive=group.Key,member,rawstock_sha256=Sha(raw),rawnew_sha256=Sha(cipher),stock_plain_sha256=Sha(plain),candidate_plain_sha256=Sha(changed),candidate=cipherPath,candidate_plain=Path.Combine(dir,file)});
 }
 int kept=0;using(var stock=new MpqArchive(source,FileAccess.Read))using(var check=new MpqArchive(candidate,FileAccess.Read))foreach(var n in Encoding.UTF8.GetString(Read(stock,"(listfile)")).Split(new[]{'\r','\n'},StringSplitOptions.RemoveEmptyEntries)){
  var wanted=expected.TryGetValue(n,out var changed)?changed:Read(stock,n);if(!Read(check,n).SequenceEqual(wanted))throw new Exception("Other member changed: "+n);if(!expected.ContainsKey(n))kept++;
 }
 archives.Add(new{archive=group.Key,source,source_sha256=FileSha(source),candidate,candidate_sha256=FileSha(candidate),changed_members=expected.Count,other_members_exact=kept});
}
var manifest=new{members=entries,archives,gui_verified=false,deployed=false,seven_day_expiry_helper_unchanged=true,entitlement_and_reward_tables_unchanged=true};File.WriteAllText(Path.Combine(root,"RESOURCE_CANDIDATE_MANIFEST.json"),JsonSerializer.Serialize(manifest,new JsonSerializerOptions{WriteIndented=true}));Console.WriteLine(JsonSerializer.Serialize(archives));

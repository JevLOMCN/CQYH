using Mir3DCrypto;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;

if(args.Length!=3)throw new ArgumentException("Usage: Inspector <client-root> <1536-byte-multi-key> <new-output-directory>");
var client=Path.GetFullPath(args[0]);var output=Path.GetFullPath(args[2]);
if(Directory.Exists(output))throw new IOException("Output already exists; preserve previous evidence.");
var key=File.ReadAllBytes(args[1]);
if(key.Length!=1536||!Constants.TryLoadSwvenMultiTablesBytes(key,"explicit-user-key")||!SwvenKeyProbe.TryValidateMultiTablesForClient(client,key))
    throw new InvalidDataException("Multi key or actual Config PAK probe failed; legacy keys are not accepted.");
Directory.CreateDirectory(output);
var samples=new List<object>();
foreach(var name in new[]{"hint.txt","item.txt","achievement.txt","pklist.txt"}) {
    if(!SwvenKeyProbe.TryProbePakEntry(client,name,out var plain))throw new InvalidDataException(name);
    samples.Add(new{name,bytes=plain.Length,sha256=Convert.ToHexString(SHA256.HashData(plain)),header=Encoding.Unicode.GetString(plain.AsSpan(0,Math.Min(80,plain.Length/2*2))).Split('\r','\n')[0]});
}
var artifacts=new List<object>();
foreach(var rel in new[]{"Binaries/Win64/MMOGame-Win64-Shipping.exe","Binaries/Win64/MirG.dll","CQYHHook.dll","MMOGame/Config/00000.pak"}) {
    var path=Path.Combine(client,rel);using var f=File.OpenRead(path);
    artifacts.Add(new{path=rel,bytes=f.Length,sha256=Convert.ToHexString(SHA256.HashData(f))});
}
var result=new{client,key_bytes=key.Length,key_sha256=Convert.ToHexString(SHA256.HashData(key)),resource_probe=true,resources_changed=false,artifacts,samples};
File.WriteAllText(Path.Combine(output,"resource-baseline.json"),JsonSerializer.Serialize(result,new JsonSerializerOptions{WriteIndented=true}));
foreach(var name in new[]{"IP.ini","MMOEngine.ini","MMOGame.ini"}) {
    var raw=SwvenConfigPak.ReadCipherEntry(client,name);
    if(raw is not null)File.WriteAllBytes(Path.Combine(output,"pak-"+name),Crypto.Decrypt(raw,name));
}
var userConfig=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),"My Games","CQYH3D","MMOGame","Config");
foreach(var name in new[]{"MMOEngine.ini","MMOGame.ini"}) {
    var path=Path.Combine(userConfig,name);
    if(File.Exists(path))File.WriteAllBytes(Path.Combine(output,"user-"+name),ClientCipher.DecryptToPlain(File.ReadAllBytes(path),path));
}
Console.WriteLine("Multi key: 1536 bytes; four PAK samples passed; client resources unchanged.");

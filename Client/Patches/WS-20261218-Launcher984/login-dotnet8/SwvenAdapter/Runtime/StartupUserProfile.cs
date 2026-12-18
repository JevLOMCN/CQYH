using System.Text;
using System.Text.RegularExpressions;

namespace OwnedSwvenStartup;

public static class StartupUserProfile
{
 public const string FolderName="GGCQYH3D";
 // Exact supported client + approved bundled content. User A/B verified this
 // known-working profile revision; it is not derived from an unrelated PE version.
 public const int CompatibleContentRevision=223019;
 public sealed record Change(byte[] Bytes,bool Changed);
 internal static (string Text,Encoding Format,bool Wide,bool Raw,byte[] Table) ReadProfile(byte[] original,string name,byte[] key) {
  if(key.Length!=1536)throw new InvalidDataException("Invalid profile tables");
  int bucket=name.ToLowerInvariant().Sum(c=>(int)c)%5;
  var table=key.AsSpan(bucket*256,256).ToArray();
  if(table.Distinct().Count()!=256)throw new InvalidDataException("Invalid profile table");
  static bool IsIni(string text) => !text.Contains('\0') && Regex.IsMatch(text,@"\A\uFEFF?(?:\s|[;#][^\r\n]*(?:\r?\n|$))*\[[^\]\r\n]+\]");
  static (string,Encoding)? Decode(byte[] bytes) {
   Encoding enc=bytes.Length>1&&(bytes[1]==0||(bytes[0]==255&&bytes[1]==254))?new UnicodeEncoding(false,false,true):
    bytes.AsSpan().StartsWith(new byte[]{239,187,191})?new UTF8Encoding(false,true):Encoding.Latin1;
   try {var s=enc.GetString(bytes);return IsIni(s)&&enc.GetBytes(s).SequenceEqual(bytes)?(s,enc):null;}
   catch(DecoderFallbackException){return null;}
  }
  bool wide=false,raw=false;
  var decoded=Decode(original.Select(b=>table[b]).ToArray());
  if(decoded==null&&original.Length>=6&&original.Length%2==0&&Enumerable.Range(0,(original.Length-2)/2).All(i=>original[3+i*2]==5)) {
   decoded=Decode(Enumerable.Range(0,(original.Length-2)/2).Select(i=>table[original[2+i*2]]).ToArray());
   wide=decoded!=null;
  }
  if(decoded==null){decoded=Decode(original);raw=decoded!=null;}
  if(decoded==null)throw new InvalidDataException("未识别的用户配置格式");
  return (decoded.Value.Item1,decoded.Value.Item2,wide,raw,table);
 }
 public static Change Prepare(byte[] original,string name,byte[] key) {
  var (text,format,wide,raw,table)=ReadProfile(original,name,key);
  string after=text;
  if(name.Equals("MMOGameSettings.ini",StringComparison.OrdinalIgnoreCase)) {
   var matches=Regex.Matches(text,@"(?im)^\s*LastUpdateVer\s*=\s*(\d+)[ \t]*\r?$");
   if(matches.Count!=1)throw new InvalidDataException("User content revision is missing or duplicated");
   if(matches[0].Groups[1].Value=="0") {
    var n=matches[0].Groups[1];after=text[..n.Index]+CompatibleContentRevision+text[(n.Index+n.Length)..];
   }
  } else if(name.Equals("MMOEngine.ini",StringComparison.OrdinalIgnoreCase)) {
   var matches=Regex.Matches(text,@"(?im)^MyDocumentsSubDirName[ \t]*=[ \t]*([^\r\n]+)");
   if(matches.Count>1)throw new InvalidDataException("Duplicate user directory setting");
   if(matches.Count==1&&matches[0].Groups[1].Value!=FolderName) {
    var n=matches[0].Groups[1];after=text[..n.Index]+FolderName+text[(n.Index+n.Length)..];
   }
  } else throw new InvalidDataException("Unexpected profile name");
  if(after==text)return new(original,false);
  var inverse=new byte[256];for(int i=0;i<256;i++)inverse[table[i]]=(byte)i;
  var bytes=format.GetBytes(after);
  if(raw)return new(bytes,true);
  var encoded=bytes.Select(b=>inverse[b]).ToArray();
  if(!wide)return new(encoded,true);
  var packed=new byte[encoded.Length*2+2];Array.Copy(original,packed,2);
  for(int i=0;i<encoded.Length;i++){packed[i*2+2]=encoded[i];packed[i*2+3]=5;}
  return new(packed,true);
 }
 public static void Initialize(string myGames,byte[] key,string output,Action<string> log) {
  var target=Path.Combine(myGames,FolderName,"MMOGame","Config");
  bool first=!Directory.Exists(target);Directory.CreateDirectory(target);
  int copied=0;
  if(first)foreach(var legacy in new[]{"CQYH3D","CQYH3D_ok"}) {
   var source=Path.Combine(myGames,legacy,"MMOGame","Config");if(!Directory.Exists(source))continue;
   if((File.GetAttributes(source)&FileAttributes.ReparsePoint)!=0)throw new InvalidDataException("User profile source is a link");
   foreach(var file in Directory.EnumerateFiles(source,"*.ini")) {
    if((File.GetAttributes(file)&FileAttributes.ReparsePoint)!=0||new FileInfo(file).Length>8*1024*1024)continue;
    var dst=Path.Combine(target,Path.GetFileName(file));if(File.Exists(dst))continue;
    File.Copy(file,dst,false);copied++;
   }
   break;
  }
  var settings=Path.Combine(target,"MMOGameSettings.ini");
  if(!File.Exists(settings)) {
   var seed=Encoding.ASCII.GetBytes("[GamePatch]\r\nLastUpdateVer=223019\r\nInfoCollected=FALSE\r\n");
   var table=key.AsSpan("mmogamesettings.ini".Sum(c=>(int)c)%5*256,256).ToArray();var inverse=new byte[256];for(int i=0;i<256;i++)inverse[table[i]]=(byte)i;
   using var f=new FileStream(settings,FileMode.CreateNew,FileAccess.Write,FileShare.None);f.Write(seed.Select(b=>inverse[b]).ToArray());
  }
  foreach(var name in new[]{"MMOGameSettings.ini","MMOEngine.ini"}) {
   var file=Path.Combine(target,name);if(!File.Exists(file))continue;
   var info=new FileInfo(file);
   if(info.Length>8*1024*1024||info.Attributes.HasFlag(FileAttributes.ReparsePoint)){log("跳过特殊配置文件 "+name);continue;}
   var before=File.ReadAllBytes(file); Change change;
   try{change=Prepare(before,name,key);}
   catch(InvalidDataException) when(name=="MMOEngine.ini" || before.Length>0){
    log("保留无法识别或版本字段异常的 "+name+"，跳过可选调整。");continue;
   }
   catch(InvalidDataException) when(before.Length==0&&name=="MMOGameSettings.ini"){
    var inv=new byte[256];int offset=name.ToLowerInvariant().Sum(c=>(int)c)%5*256;
    for(int i=0;i<256;i++)inv[key[offset+i]]=(byte)i;
    change=new Change(Encoding.ASCII.GetBytes("[GamePatch]\r\nLastUpdateVer=223019\r\nInfoCollected=FALSE\r\n").Select(b=>inv[b]).ToArray(),true);
   }
   if(!change.Changed)continue;
   var backup=Path.Combine(output,"user-profile-before");Directory.CreateDirectory(backup);File.WriteAllBytes(Path.Combine(backup,name),before);
   var temporary=file+".init-"+Guid.NewGuid().ToString("N");
   try {File.WriteAllBytes(temporary,change.Bytes);if(!File.ReadAllBytes(file).SequenceEqual(before))throw new IOException("User profile changed concurrently");File.Move(temporary,file,true);}
   finally{if(File.Exists(temporary))File.Delete(temporary);}
  }
  log($"用户配置已准备：{FolderName}；迁移{copied}项配置，原目录保留；首次内容版本初始化已启用。");
 }
}

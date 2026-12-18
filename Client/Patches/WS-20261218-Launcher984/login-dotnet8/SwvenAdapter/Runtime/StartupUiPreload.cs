using System.Text;
using System.Text.RegularExpressions;

namespace OwnedSwvenStartup;

// Byte-preserving config policy. Changes only the explicit PreLoad boolean on
// named non-login panels. Widget classes, SWF paths, dependencies and functions stay.
public static class StartupUiPreload
{
 public static readonly IReadOnlySet<string> Deferred = new HashSet<string>(StringComparer.OrdinalIgnoreCase) {
  "Charactor","Mail","MailRead","Shop","ShopMessage","SkillSetting","Activity","ActivityQuit",
  "GuildCreate","GuildInstruction","GuildView","GuildWarehouse","GuildWarView","Handbook",
  "JourneyView","JourneyComplete","Mall","QuestNormal","Assist","GameAssist","Warehouse",
  "Consign","Physique","CQPower","MilitaryOrders"
 };
 public static readonly IReadOnlySet<string> Early = new HashSet<string>(StringComparer.OrdinalIgnoreCase){"User","Select"};
 public sealed record Candidate(byte[] Bytes,bool Changed,string[] Views,string Format){public string[] Preloaded {get;init;}=[];}
 public static void ApplyUserConfig(byte[] key,string output,Action<string> log)
 {
  var config=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),"My Games",StartupUserProfile.FolderName,"MMOGame","Config");
  foreach(var name in new[]{"MMOUI.ini","MMOUIHD.ini"}){
   var path=Path.Combine(config,name);if(!File.Exists(path))continue;
   try{
    var before=File.ReadAllBytes(path);var result=Prepare(before,key,name);if(!result.Changed)continue;
    File.Copy(path,Path.Combine(output,name+".before"),false);
    var pending=path+".startup-"+Guid.NewGuid().ToString("N")+".tmp";
    try{
     File.WriteAllBytes(pending,result.Bytes);
     if(!File.ReadAllBytes(path).SequenceEqual(before))throw new IOException("User UI config changed concurrently");
     File.Move(pending,path,true);
    }finally{if(File.Exists(pending))File.Delete(pending);}
    log($"启动预加载优化：{name} 延后 {result.Views.Length} 个非登录面板，提前准备 {result.Preloaded.Length} 个登录面板，其他设置保留。");
   }catch(Exception ex) when(ex is IOException or UnauthorizedAccessException or InvalidDataException){
    log("用户UI预加载配置未修改："+name+" / "+ex.GetType().Name);
   }
  }
 }
 public static (string Text,string[] Views,string[] Preloaded) Rewrite(string text)
 {
  var views=new List<string>();var early=new List<string>();
  var changed=Regex.Replace(text,@"(?im)^[ \t]*[+]?ViewData[ \t]*=[^\r\n]*",m=>{
   var name=Regex.Match(m.Value,"ViewName[ \\t]*=[ \\t]*\"([^\"]+)\"",RegexOptions.IgnoreCase);
   if(!name.Success)return m.Value;
   if(Early.Contains(name.Groups[1].Value)){
    var flags=Regex.Matches(m.Value,@"\bPreLoad[ \t]*=[ \t]*(TRUE|FALSE)\b",RegexOptions.IgnoreCase);
    if(flags.Count>1)throw new InvalidDataException("Duplicate login PreLoad flag");
    if(flags.Count==1){
     if(flags[0].Groups[1].Value.Equals("TRUE",StringComparison.OrdinalIgnoreCase))return m.Value;
     early.Add(name.Groups[1].Value);var f=flags[0].Groups[1];return m.Value[..f.Index]+"TRUE"+m.Value[(f.Index+f.Length)..];
    }
    var close=m.Value.LastIndexOf(')');if(close<0)throw new InvalidDataException("Invalid login view row");
    early.Add(name.Groups[1].Value);return m.Value[..close]+",PreLoad=TRUE"+m.Value[close..];
   }
   if(!Deferred.Contains(name.Groups[1].Value))return m.Value;
   var preload=Regex.Matches(m.Value,@"\bPreLoad[ \t]*=[ \t]*TRUE\b",RegexOptions.IgnoreCase);
   if(preload.Count==0)return m.Value;
   if(preload.Count!=1)throw new InvalidDataException("Duplicate panel PreLoad flag");
   views.Add(name.Groups[1].Value);
   var p=preload[0];var at=p.Value.LastIndexOf("TRUE",StringComparison.OrdinalIgnoreCase);
   var replacement=p.Value[..at]+"FALSE";
   return m.Value[..p.Index]+replacement+m.Value[(p.Index+p.Length)..];
  });
  return (changed,views.ToArray(),early.ToArray());
 }
 public static Candidate Prepare(byte[] original,byte[] key,string fileName)
 {
  if(!new[]{"MMOUIHD.ini","MMOUI.ini"}.Contains(fileName,StringComparer.OrdinalIgnoreCase))throw new InvalidDataException("Unexpected user UI config name");
  if(key.Length!=1536)throw new InvalidDataException("Expected six resource tables");
  var bucket=fileName.ToLowerInvariant().Sum(c=>(int)c)%5;
  var decode=key.AsSpan(bucket*256,256).ToArray();
  if(decode.Distinct().Count()!=256)throw new InvalidDataException("Invalid resource table");
  var encode=new byte[256];for(int i=0;i<256;i++)encode[decode[i]]=(byte)i;
  var plain=original.Select(b=>decode[b]).ToArray();
  bool wide=plain.Length>=4&&plain[0]==0xff&&plain[1]==0xfe;
  var unicode=new UnicodeEncoding(false,false,true);
  var text=wide?unicode.GetString(plain,2,plain.Length-2):Encoding.Latin1.GetString(plain);
  if(text.Length<8||text[0]!='['||text.Contains('\0'))throw new InvalidDataException("Unexpected UI config byte format");
  var result=Rewrite(text);
  if(result.Views.Length==0&&result.Preloaded.Length==0)return new(original,false,[],wide?"multi/UTF16LE":"multi/ordinary");
  var bytes=wide?new byte[]{0xff,0xfe}.Concat(unicode.GetBytes(result.Text)).ToArray():Encoding.Latin1.GetBytes(result.Text);
  var output=bytes.Select(b=>encode[b]).ToArray();
  var round=output.Select(b=>decode[b]).ToArray();
  if(!round.SequenceEqual(bytes))throw new InvalidDataException("UI config roundtrip failed");
  return new(output,true,result.Views,wide?"multi/UTF16LE":"multi/ordinary"){Preloaded=result.Preloaded};
 }
}

using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;

if(args.Length==2&&args[0]=="--snapshot-owned"){OwnedReflection.Run(Path.GetFullPath(args[1]),true);return;}
if(args.Length is <1 or >2||!Directory.Exists(args[0]))throw new ArgumentException("Existing private output directory and optional user-confirmed PID required");
int existingPid=args.Length==2?int.Parse(args[1]):0;
string output=Path.GetFullPath(args[0]);const string target=@"C:\CQYH\swvenClassis\Binaries\Win64\MMOGame-Win64-Shipping.exe";
const string expectedSha="084CECE9319D45D5DCD9702C79D7C78DC922C0ADE300C965ED1B32B5D058D26E";
using(var file=File.OpenRead(target))if(Convert.ToHexString(SHA256.HashData(file))!=expectedSha)throw new InvalidDataException("Client build changed");
Encoding.RegisterProvider(CodePagesEncodingProvider.Instance);
var key=File.ReadAllBytes(@"C:\CQYH\swvenClassis\keys\swven_multi_tables.bin");if(key.Length!=1536)throw new InvalidDataException("Resource-log table length");
var started=DateTimeOffset.Now;var seen=new HashSet<int>();var moduleChecked=new HashSet<int>();var excluded=new HashSet<int>();var sampledAt=new Dictionary<int,DateTimeOffset>();var logLengths=new Dictionary<string,long>();int samples=0;
var options=new JsonSerializerOptions{WriteIndented=true};
void Save(string name,object value)=>File.WriteAllText(Path.Combine(output,name),JsonSerializer.Serialize(value,options));
void Status(string message)=>File.AppendAllText(Path.Combine(output,"watcher.log"),DateTimeOffset.Now.ToString("O")+" "+message+Environment.NewLine);
Save("watcher-ready.json",new{pid=Environment.ProcessId,started,existing_user_confirmed_pid=existingPid,read_only=true,inject_dll=false,modify_client=false,scope="user-started successful third-party game session; no credential collection"});
Status("READY: waiting for user-started exact client; no process injection or network requests.");
var logRoot=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),@"My Games\CQYH3D\MMOGame\Logs");
var connections=new HashSet<string>();
while(DateTimeOffset.Now-started<TimeSpan.FromMinutes(15)&&!File.Exists(Path.Combine(output,"stop.request"))){
 foreach(var process in Process.GetProcessesByName("MMOGame-Win64-Shipping"))using(process){
  try{
   if(excluded.Contains(process.Id)||(existingPid!=0&&process.Id!=existingPid)||!string.Equals(process.MainModule?.FileName,target,StringComparison.OrdinalIgnoreCase)||(process.Id!=existingPid&&process.StartTime.ToUniversalTime()<started.UtcDateTime.AddSeconds(-2)))continue;
   if(seen.Add(process.Id)){Save("user-client-"+process.Id+".json",new{pid=process.Id,path=target,startTime=process.StartTime,sha256=expectedSha,sessionKind="user-owned normal third-party login",not_agent_launched=true});Status("Observed normal client PID="+process.Id);}
   if(!moduleChecked.Contains(process.Id)&&DateTime.Now-process.StartTime>TimeSpan.FromSeconds(18)){
    var modules=process.Modules.Cast<ProcessModule>().Select(m=>m.ModuleName).ToArray();bool clean=!modules.Any(n=>n is "SwvenLoginTrace.dll" or "SwvenRoleDispatchTrace.dll");Save("module-audit-"+process.Id+".json",new{pid=process.Id,clean_no_agent_diagnostic_dlls=clean,modules});moduleChecked.Add(process.Id);if(!clean){excluded.Add(process.Id);Status("Excluded diagnostic instance PID="+process.Id);continue;}
   }
   foreach(var row in TcpRows.ForPid(process.Id))if(connections.Add(row))File.AppendAllText(Path.Combine(output,"game-connections.jsonl"),JsonSerializer.Serialize(new{time=DateTimeOffset.Now,pid=process.Id,connection=row})+Environment.NewLine);
   if(moduleChecked.Contains(process.Id)&&DateTime.Now-process.StartTime>TimeSpan.FromSeconds(28)&&DateTimeOffset.Now-sampledAt.GetValueOrDefault(process.Id)>TimeSpan.FromSeconds(3)){
    sampledAt[process.Id]=DateTimeOffset.Now;
    var snap=Path.Combine(output,"state-"+(samples++).ToString("D4"));Directory.CreateDirectory(snap);File.WriteAllText(Path.Combine(snap,"owned-client.pid"),process.Id.ToString());
    try{OwnedReflection.Run(snap,true);File.WriteAllText(Path.Combine(snap,"time.txt"),DateTimeOffset.Now.ToString("O"));}
    catch(Exception e){Save(Path.GetFileName(snap)+"-unavailable.json",new{pid=process.Id,type=e.GetType().Name,reason=e.Message});}
    if(Directory.Exists(logRoot))foreach(string file in Directory.EnumerateFiles(logRoot,"*.log").Where(p=>Path.GetFileName(p)=="Launch.log"||Path.GetFileName(p).StartsWith("MirG_"+process.Id+"_"))){
     var info=new FileInfo(file);if(info.LastWriteTimeUtc<process.StartTime.ToUniversalTime()||logLengths.GetValueOrDefault(file,-1)==info.Length)continue;
     try{using var read=new FileStream(file,FileMode.Open,FileAccess.Read,FileShare.ReadWrite);if(read.Length>16*1024*1024)continue;byte[] bytes=new byte[read.Length];read.ReadExactly(bytes);string text;
      if(Path.GetFileName(file)=="Launch.log"){for(int i=0;i<bytes.Length;i++)bytes[i]=key[1280+bytes[i]];text=Encoding.GetEncoding(936).GetString(bytes);}else text=Encoding.UTF8.GetString(bytes);
      var lines=text.Split('\n').Where(l=>!Regex.IsMatch(l,@"command.?line|-start=|/ticket:|password|passwd|ticket=|token=",RegexOptions.IgnoreCase)).Select(l=>Regex.Replace(l,@"[A-Za-z0-9+/]{80,}={0,2}","<redacted-long-value>"));
      File.WriteAllLines(Path.Combine(output,Path.GetFileName(file)+".sanitized.txt"),lines);
      logLengths[file]=info.Length;
     }catch(IOException){}
    }
   }
  }catch(Exception e){Status("Read-only observation unavailable: "+e.GetType().Name);}
 }
 await Task.Delay(2000);
}
Save("watcher-complete.json",new{ended=DateTimeOffset.Now,processes=seen.ToArray(),samples,remote_actions=0,client_writes=0});
static class TcpRows{
 [DllImport("iphlpapi.dll")]static extern uint GetExtendedTcpTable(nint table,ref int size,bool order,int family,int cls,int reserved);
 public static IEnumerable<string> ForPid(int pid){var rows=new List<string>();int bytes=0;GetExtendedTcpTable(0,ref bytes,false,2,5,0);if(bytes<4)return rows;nint memory=Marshal.AllocHGlobal(bytes);
  try{if(GetExtendedTcpTable(memory,ref bytes,false,2,5,0)!=0)return rows;int count=Marshal.ReadInt32(memory);for(int i=0;i<count;i++){nint at=memory+4+i*24;if(Marshal.ReadInt32(at,20)!=pid)continue;
   int Port(int off){int v=Marshal.ReadInt32(at,off);return ((v&255)<<8)|((v>>8)&255);}var local=new System.Net.IPAddress((long)(uint)Marshal.ReadInt32(at,4));var remote=new System.Net.IPAddress((long)(uint)Marshal.ReadInt32(at,12));rows.Add($"{local}:{Port(8)} -> {remote}:{Port(16)} state={Marshal.ReadInt32(at)}");}}
  finally{Marshal.FreeHGlobal(memory);}return rows;
 }
}

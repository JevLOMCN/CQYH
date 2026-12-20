using System.Diagnostics;
using System.Globalization;
using System.Net;
using System.Security.Cryptography;
using System.Text;

namespace Wushuang.Launcher;

internal static class LauncherUpdate
{
    private const string Receipt = "CQYH_LAUNCHER_RECEIPT";
    private const string EventPrefix = @"Local\CQYH.Launcher.";
    private const long MaxBytes = 512L * 1024 * 1024;
    private static string Self => Environment.ProcessPath ?? throw new IOException();
    private static string Backup(string nonce) => Self + ".previous-" + nonce;
    internal sealed record Offer(Version Version, long Length, string Hash);

    internal static Offer Parse(string line, string channel)
    {
        var fields = line.TrimEnd('\r','\n').Split('|');
        if (fields.Length != 6 || fields[0] != "CQYH1" || fields[1] != channel ||
            !Version.TryParse(fields[2], out var version) || version.Build < 0 || version.Revision >= 0 ||
            fields[2] != version.ToString() ||
            !long.TryParse(fields[3], NumberStyles.None, CultureInfo.InvariantCulture, out long len) ||
            len is < 1 or > MaxBytes || !IsDigest(fields[4])) throw new InvalidDataException();
        using var key = ECDsa.Create();
        key.ImportSubjectPublicKeyInfo(Convert.FromBase64String(PublisherKey.Public), out _);
        if (!key.VerifyData(Encoding.UTF8.GetBytes(string.Join('|', fields, 0, 5)),
            Convert.FromBase64String(fields[5]), HashAlgorithmName.SHA256))
            throw new CryptographicException();
        return new Offer(version, len, fields[4]);
    }

    private static bool IsDigest(string s) => s.Length == 64 && s.All(char.IsAsciiHexDigitUpper);
    private static FileStream Read(string file) => new(file, FileMode.Open, FileAccess.Read, FileShare.Read);
    private static string Digest(Stream stream) => Convert.ToHexString(SHA256.HashData(stream));
    private static bool Matches(string file, string expected)
    {
        if (!File.Exists(file) || File.GetAttributes(file).HasFlag(FileAttributes.ReparsePoint)) return false;
        using var f = Read(file);
        return Digest(f) == expected;
    }

    // Acknowledge only when WinForms has actually shown the replacement window.
    internal static bool? AcceptHandoff()
    {
        string? value = Environment.GetEnvironmentVariable(Receipt);
        if (value == null) return null;
        Environment.SetEnvironmentVariable(Receipt, null);
        var parts = value.Split('|');
        if (parts.Length != 2 || !Guid.TryParseExact(parts[0], "N", out _) || !IsDigest(parts[1])) return null;
        try
        {
            using var ack = EventWaitHandle.OpenExisting(EventPrefix + parts[0]);
            ack.Set();
            _ = Task.Run(async () =>
            {
                var path = Backup(parts[0]);
                for (int n=0; n<30; ++n)
                {
                    await Task.Delay(500);
                    try
                    {
                        if (Matches(path,parts[1]))File.Delete(path);
                        var helper=Tool(parts[0]);
                        if(Matches(helper,parts[1]))File.Delete(helper);
                        return;
                    }
                    catch (Exception e) when (e is IOException or UnauthorizedAccessException) { }
                }
            });
            return true;
        }
        catch (WaitHandleCannotBeOpenedException) { return false; }
    }

    internal static async Task<bool> CheckAsync(CloudInstall install,CloudPlan plan,Version current, Func<bool> busy,
        Action<string,int> report, CancellationToken ct)
    {
        if (busy() || !Self.EndsWith(".exe",StringComparison.OrdinalIgnoreCase)) throw new IOException("请先退出游戏");
        var next=new Offer(plan.Version,plan.Launcher.Size,plan.Launcher.Sha);
        if (next.Version <= current) return false;
        var nonce = Guid.NewGuid().ToString("N");

        using var gate = new FileStream(Self+".cqyh-update",FileMode.CreateNew,FileAccess.Write,FileShare.None,1,FileOptions.DeleteOnClose);
        // Another running copy or game should never be disrupted.
        if (busy() || File.GetAttributes(Self).HasFlag(FileAttributes.ReparsePoint)) throw new IOException();
        // Another copy could have already updated this installation during the request.
        var installed = FileVersionInfo.GetVersionInfo(Self);
        if (new Version(installed.FileMajorPart,installed.FileMinorPart,installed.FileBuildPart) != current)
            throw new IOException();
        string title=$"正在更新登录器至 V{next.Version}";
        report(title,0);
        var rows=await install.LocateAsync(new[]{plan.Launcher},ct);
        var partial=Self+".cloud-"+next.Hash+".part";
        if(File.Exists(partial)&&File.GetAttributes(partial).HasFlag(FileAttributes.ReparsePoint))throw new IOException();
        int percent=-1;
        await install.DownloadAsync(plan.Launcher,rows[plan.Launcher.Source],partial,n=>{
            int value=(int)(n*100/next.Length);
            if(percent!=value)report(value==100?"下载完成，正在校验新版登录器":title,percent=value);
        },ct);
        if(busy())throw new IOException("请先退出游戏");
        ct.ThrowIfCancellationRequested();
        report("下载完成，正在校验新版登录器",100);
        if(!Matches(partial,next.Hash)||BuildOf(partial)!=next.Version)throw new InvalidDataException();
        if(!CloudPlan.Eq.Equals(Path.GetFullPath(install.Root).TrimEnd('\\'),Path.GetDirectoryName(Self)?.TrimEnd('\\')))
            throw new IOException("请直接打开所选目录中的登录器");
        report("校验通过，正在准备自动重启",100);
        return await Task.Run(()=>BeginSwap(nonce,next,ct));
    }

    private const string Worker = "CQYH_SWAP_V2";
    private static string Tool(string id)=>Path.Combine(Path.GetDirectoryName(Self)!,"CQYH.Update-"+id+".exe");
    private static Version BuildOf(string path){
        var v=FileVersionInfo.GetVersionInfo(path);
        return new Version(v.FileMajorPart,v.FileMinorPart,v.FileBuildPart);
    }
    private static ProcessStartInfo StartInfo(string path)=>new(path){
        WorkingDirectory=Path.GetDirectoryName(path)!,UseShellExecute=false
    };
    private static bool BeginSwap(string id,Offer next,CancellationToken ct){
        using var ready=new EventWaitHandle(false,EventResetMode.ManualReset,EventPrefix+"prepare."+id,out bool fresh);
        if(!fresh)throw new IOException();
        using var commit=new EventWaitHandle(false,EventResetMode.ManualReset,EventPrefix+"commit."+id,out fresh);
        if(!fresh)throw new IOException();
        var helper=Tool(id);
        using var old=Read(Self);
        var before=Digest(old);
        File.Copy(Self,helper,false);
        File.SetAttributes(helper,FileAttributes.Normal);
        try{
            using var pinned=Read(helper);
            if(Digest(pinned)!=before)throw new InvalidDataException();
            var start=StartInfo(helper);
            start.Environment[Worker]=id+"|"+Environment.ProcessId+"|"+before+"|"+next.Hash;
            using var worker=Process.Start(start)??throw new IOException();
            for(int i=0;i<180;i++){
                ct.ThrowIfCancellationRequested();
                if(ready.WaitOne(250)){commit.Set();return true;}
                if(worker.HasExited)break;
            }
            throw new IOException("更新准备失败，请退出其他登录器后重试（U06）");
        }catch{
            try{if(Matches(helper,before))File.Delete(helper);}catch(IOException){}catch(UnauthorizedAccessException){}
            throw;
        }
    }
    private static bool Transient(Exception e)=>e is IOException or UnauthorizedAccessException or System.ComponentModel.Win32Exception;
    private static void Retry(Action action){
        for(int n=0;;n++){
            try{action();return;}
            catch(Exception e) when(n<32 && Transient(e)){Thread.Sleep(Math.Min(500,75*(n+1)));}
        }
    }
    // This copy runs from the same directory. No arbitrary destination or
    // unsigned executable is accepted from the command line or environment.
    internal static bool RunWorker(){
        var value=Environment.GetEnvironmentVariable(Worker);
        if(value==null){
            // Remove only copies of this exact launcher left by a prior failed handoff.
            // A worker started for the update is still running until its parent exits.
            if(Environment.GetEnvironmentVariable(Receipt)==null){
                try{
                    string? mine=null;
                    foreach(var f in Directory.EnumerateFiles(Path.GetDirectoryName(Self)!,"CQYH.Update-*.exe")){
                        var name=Path.GetFileNameWithoutExtension(f);
                        if(name.Length!=44 || !Guid.TryParseExact(name[12..],"N",out _) || CloudPlan.Eq.Equals(Self,f))continue;
                        if(DateTime.UtcNow-File.GetCreationTimeUtc(f)<TimeSpan.FromMinutes(3))continue;
                        if(mine==null){using var src=Read(Self);mine=Digest(src);}
                        if(Matches(f,mine))File.Delete(f);
                    }
                }catch(Exception e)when(Transient(e)){}
            }
            return false;
        }
        Environment.SetEnvironmentVariable(Worker,null);
        var fields=value.Split('|');
        if(fields.Length!=4||!Guid.TryParseExact(fields[0],"N",out _)||
           !int.TryParse(fields[1],out var pid)||!IsDigest(fields[2])||!IsDigest(fields[3])||
           !CloudPlan.Eq.Equals(Self,Tool(fields[0])))return true;
        var id=fields[0];var before=fields[2];var after=fields[3];
        bool agreed=false;
        string stage="U06";
        try{
            using var parent=Process.GetProcessById(pid);
            var path=parent.MainModule!.FileName;
            var dir=Path.GetDirectoryName(Self)!;
            if(!CloudPlan.Eq.Equals(Path.GetDirectoryName(path),dir)||!path.EndsWith(".exe",StringComparison.OrdinalIgnoreCase)
               ||CloudPlan.Eq.Equals(path,Self)||!Matches(path,before)||!Matches(Self,before))return true;
            var plan=CloudPlan.Read(File.ReadAllBytes(CloudPlan.Target(dir,".cqyh/accepted.json")),dir);
            var part=path+".cloud-"+after+".part";
            if(plan.Launcher.Sha!=after||plan.Version<=BuildOf(path)||!Matches(part,after)||
               new FileInfo(part).Length!=plan.Launcher.Size||BuildOf(part)!=plan.Version)return true;
            using var ready=EventWaitHandle.OpenExisting(EventPrefix+"prepare."+id);
            using var commit=EventWaitHandle.OpenExisting(EventPrefix+"commit."+id);
            ready.Set();
            if(!commit.WaitOne(15000))return true;
            agreed=true;stage="U07";
            if(!parent.WaitForExit(60000))throw new IOException();
            using var gate=new FileStream(path+".cqyh-update",FileMode.CreateNew,FileAccess.Write,FileShare.None,1,FileOptions.DeleteOnClose);
            if(!Matches(path,before)||!Matches(part,after))throw new InvalidDataException();
            var backup=path+".previous-"+id;
            using var ack=new EventWaitHandle(false,EventResetMode.ManualReset,EventPrefix+id,out bool fresh);
            if(!fresh)throw new IOException();
            stage="U08";
            // Back up before the atomic same-volume rename. Never remove the
            // only copy of the working launcher, even on a power interruption.
            Retry(()=>File.Copy(path,backup,false));
            if(!Matches(backup,before))throw new InvalidDataException();
            File.SetAttributes(backup,FileAttributes.Normal);
            var attrs=File.GetAttributes(path);
            bool wasReadOnly=(attrs&FileAttributes.ReadOnly)!=0;
            bool replaced=false;
            try{
                if(wasReadOnly)File.SetAttributes(path,attrs&~FileAttributes.ReadOnly);
                Retry(()=>File.Move(part,path,true));
                replaced=true;
                stage="U09";
                using var pinned=Read(path);
                if(Digest(pinned)!=after)throw new InvalidDataException();
                var start=StartInfo(path);
                start.Environment[Receipt]=id+"|"+before;
                Process? child=null;
                Retry(()=>child=Process.Start(start)??throw new IOException());
                using(child){
                    for(int i=0;i<240;i++){
                        if(ack.WaitOne(250))return true;
                        if(child!.HasExited)break;
                    }
                    if(ack.WaitOne(0))return true;
                    throw new IOException();
                }
            }catch{
                if(replaced){
                    if(!Matches(path,after)||!Matches(backup,before))throw new InvalidDataException();
                    if(!File.Exists(part))File.Copy(path,part,false);
                    Retry(()=>File.Move(backup,path,true));
                    if(!Matches(path,before))throw new InvalidDataException();
                }else if(Matches(path,before)&&Matches(backup,before))File.Delete(backup);
                if(wasReadOnly&&Matches(path,before))File.SetAttributes(path,attrs);
                throw;
            }
        }catch(Exception e){
            if(agreed)MessageBox.Show("更新未完成，请关闭游戏和其他登录器后重新打开。请保留下载文件。\r\n反馈编号 "+stage+"-"+e.HResult.ToString("X8"),"登录器更新",MessageBoxButtons.OK,MessageBoxIcon.Warning);
        }
        return true;
    }
}

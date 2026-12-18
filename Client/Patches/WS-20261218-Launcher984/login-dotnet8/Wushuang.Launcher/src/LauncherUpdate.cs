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
                        if (!Matches(path,parts[1])) return;
                        File.Delete(path);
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
        string temp = Self + ".download-" + nonce;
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
            if(percent!=value)report(title,percent=value);
        },ct);
        if(busy())throw new IOException("请先退出游戏");
        ct.ThrowIfCancellationRequested();
        report("正在启动新版登录器",100);
        File.Move(partial,temp);
        try {return await Task.Run(()=>ReplaceAndStart(temp,nonce,next));}
        finally {if(File.Exists(temp))File.Delete(temp);}
    }

    private static bool ReplaceAndStart(string temp,string nonce,Offer offer)
    {
        string digest=offer.Hash;
        using var ready=new EventWaitHandle(false,EventResetMode.ManualReset,EventPrefix+nonce,out bool unique);
        if(!unique)throw new IOException();
        string old;
        using(var f=Read(Self))old=Digest(f);
        if(old==digest)throw new InvalidDataException();
        string backup=Backup(nonce);
        if(File.Exists(backup)||!Matches(temp,digest))throw new InvalidDataException();
        var build=FileVersionInfo.GetVersionInfo(temp);
        if (new Version(build.FileMajorPart,build.FileMinorPart,build.FileBuildPart) != offer.Version)
            throw new InvalidDataException();
        try
        {
            File.Replace(temp,Self,backup);
            using var image=Read(Self);
            if(Digest(image)!=digest)throw new InvalidDataException();
            var start=new ProcessStartInfo(Self){UseShellExecute=false,WorkingDirectory=Path.GetDirectoryName(Self)!};
            start.Environment[Receipt]=nonce+"|"+old;
            using var child=Process.Start(start)??throw new IOException();
            for(int i=0;i<180;i++)
            {
                if(ready.WaitOne(250))return true;
                if(child.HasExited)break;
            }
            if(ready.WaitOne(0))return true;
            throw new IOException();
        }
        catch
        {
            if(Matches(backup,old))
            {
                if(!File.Exists(Self))File.Move(backup,Self);
                else if(Matches(Self,digest))File.Move(backup,Self,true);
            }
            throw;
        }
    }
}


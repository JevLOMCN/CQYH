using System.Security.Cryptography;
using System.Text.Json;
using System.Net;
using LanzouDownloader.Models;
using Wushuang.Launcher.Core;

namespace Wushuang.Launcher;

internal sealed class CloudInstall(string root,Share share)
{
    internal string Root=>root;
    internal static string IndexName=>CloudPlan.Index;
    string Safe(string name)=>CloudPlan.Target(root,name);
    internal readonly record struct ScanProgress(string Name,int Completed,int Count,long Checked,long Total,int? FilePercent);
    internal Action<string,int>? DownloadVerification { get; set; }
    internal static async Task<string> HashAsync(string path,CancellationToken ct,Action<long>? report=null)
    {
        await using var f=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.Read,262144,true);
        if(report==null)return Convert.ToHexString(await SHA256.HashDataAsync(f,ct));
        using var sha=IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
        var buffer=System.Buffers.ArrayPool<byte>.Shared.Rent(512*1024);
        try
        {
            long done=0;
            var watch=System.Diagnostics.Stopwatch.StartNew();
            report(0);
            while(true)
            {
                var bytes=await f.ReadAsync(buffer.AsMemory(),ct).ConfigureAwait(false);
                if(bytes==0)break;
                sha.AppendData(buffer,0,bytes);
                done+=bytes;
                if(watch.ElapsedMilliseconds>=100){report(done);watch.Restart();}
            }
            ct.ThrowIfCancellationRequested();
            report(done);
            return Convert.ToHexString(sha.GetHashAndReset());
        }
        finally {System.Buffers.ArrayPool<byte>.Shared.Return(buffer);}
    }
    internal async Task<CloudPlan> ReadAsync(CancellationToken token)
    {
        using var deadline=CancellationTokenSource.CreateLinkedTokenSource(token);
        deadline.CancelAfter(TimeSpan.FromSeconds(60));
        var ct=deadline.Token;
        var rows=await share.ListAsync(new(CloudPlan.Eq),ct);
        var index=rows.SingleOrDefault(x=>x.RelativePath==IndexName)??throw new FileNotFoundException(IndexName);
        using var response=await share.OpenAsync(index,0,ct);
        response.EnsureSuccessStatusCode();
        using var body=await response.Content.ReadAsStreamAsync(ct);
        using var buf=new MemoryStream();
        var chunk=new byte[65536];
        int count;
        while((count=await body.ReadAsync(chunk,ct))>0)
        {
            if(buf.Length+count>16777216)throw new InvalidDataException();
            buf.Write(chunk,0,count);
        }
        var data=buf.ToArray();
        var plan=CloudPlan.Read(data,root);
        var history=Safe(".cqyh/accepted.json");
        if(File.Exists(history))
        {
            var last=await File.ReadAllBytesAsync(history,ct);
            var previous=CloudPlan.Read(last,root);
            if(plan.Revision<previous.Revision||plan.Revision==previous.Revision&&!data.SequenceEqual(last))
                throw new InvalidDataException("清单版本回退或重复");
        }
        Directory.CreateDirectory(Safe(".cqyh"));
        var next=Safe(".cqyh/"+Guid.NewGuid().ToString("N"));
        await File.WriteAllBytesAsync(next,data,ct);
        File.Move(next,history,true);
        return plan;
    }
    internal async Task<List<CloudFile>> ScanAsync(CloudPlan plan,CancellationToken ct,IProgress<ScanProgress>? meter=null)
    {
        string cache=Safe(".cqyh/scan.json");
        Dictionary<string,string> known=new();
        if(File.Exists(cache))
            try{known=JsonSerializer.Deserialize<Dictionary<string,string>>(await File.ReadAllBytesAsync(cache,ct))??new();}
            catch(JsonException){}
        var fresh=new Dictionary<string,string>();
        List<CloudFile> delta=new();
        long total=plan.Files.Sum(x=>x.Size), scanned=0;
        int completed=0;
        foreach(var item in plan.Files)
        {
            ct.ThrowIfCancellationRequested();
            var p=Safe(item.Path);
            var f=new FileInfo(p);
            void Show(long amount)
            {
                meter?.Report(new(item.Path,completed,plan.Files.Count,scanned+amount,total,
                    (int)Math.Min(100,amount*100/Math.Max(1,item.Size))));
            }
            if(!f.Exists || f.Length!=item.Size)delta.Add(item);
            else
            {
                string stamp=item.Sha+":"+f.Length+":"+f.LastWriteTimeUtc.Ticks;
                bool matches=known.GetValueOrDefault(item.Path)==stamp;
                if(!matches)
                {
                    var actual=await HashAsync(p,ct,Show).ConfigureAwait(false);
                    matches=actual==item.Sha ||
                        (item.Path==SwvenBootstrap.RoadPath && item.Sha==SwvenBootstrap.RoadBase &&
                         actual==SwvenBootstrap.Road99) ||
                        await SwvenCppAdapter.MatchesMenuAsync(item,p,ct).ConfigureAwait(false);
                }
                if(matches)fresh[item.Path]=stamp;
                else delta.Add(item);
            }
            scanned+=item.Size;
            meter?.Report(new(item.Path,++completed,plan.Files.Count,scanned,total,null));
        }
        Directory.CreateDirectory(Safe(".cqyh"));
        string temp=Safe(".cqyh/"+Guid.NewGuid().ToString("N"));
        await File.WriteAllBytesAsync(temp,JsonSerializer.SerializeToUtf8Bytes(fresh),ct);
        File.Move(temp,cache,true);
        return delta;
    }
    internal async Task<Dictionary<string,ShareFileItem>> LocateAsync(IEnumerable<CloudFile> files,CancellationToken ct)
    {
        var paths=new HashSet<string>(CloudPlan.Eq);
        var folders=new HashSet<string>(CloudPlan.Eq);
        foreach(var item in files)
        {
            paths.Add(item.Source);
            for(int pos=0;(pos=item.Source.IndexOf('/',pos+1))>0;)folders.Add(item.Source[..pos]);
        }
        var rows=await share.ListAsync(folders,ct);
        var byPath=rows.Where(x=>paths.Contains(x.RelativePath)).ToDictionary(x=>x.RelativePath,CloudPlan.Eq);
        if(byPath.Count!=paths.Count)throw new InvalidDataException("云端缺少文件");
        return byPath;
    }
    internal async Task DownloadAsync(CloudFile item,ShareFileItem remote,string stage,Action<long> progress,CancellationToken ct)
    {
        for(int attempt=0;;attempt++)
        {
            ct.ThrowIfCancellationRequested();
            try
            {
                long offset=File.Exists(stage)?new FileInfo(stage).Length:0;
                if(offset>item.Size)throw new InvalidDataException();
                if(offset<item.Size)
                {
                    using var r=await share.OpenAsync(remote,offset,ct);
                    if(r.StatusCode==HttpStatusCode.OK)offset=0;
                    else if(r.StatusCode==HttpStatusCode.PartialContent)
                    {
                        var range=r.Content.Headers.ContentRange;
                        if(range?.From!=offset||range.Length!=item.Size)throw new InvalidDataException();
                    }
                    else throw new HttpRequestException("文件请求失败 "+(int)r.StatusCode);
                    if(r.Content.Headers.ContentLength is long length && length!=item.Size-offset)throw new InvalidDataException();
                    await using var input=await r.Content.ReadAsStreamAsync(ct);
                    await using var output=new FileStream(stage,offset==0?FileMode.Create:FileMode.Append,FileAccess.Write,FileShare.None,131072,true);
                    using var deadline=CancellationTokenSource.CreateLinkedTokenSource(ct);
                    byte[] buffer=new byte[131072];
                    int read;
                    while(true)
                    {
                        deadline.CancelAfter(TimeSpan.FromSeconds(40));
                        read=await input.ReadAsync(buffer,deadline.Token);
                        if(read==0)break;
                        offset+=read;
                        if(offset>item.Size)throw new InvalidDataException();
                        await output.WriteAsync(buffer.AsMemory(0,read),ct);
                        progress(offset);
                    }
                    if(offset!=item.Size)throw new EndOfStreamException();
                    output.Flush(true);
                }
                if(item.Size==0&&!File.Exists(stage))await File.WriteAllBytesAsync(stage,Array.Empty<byte>(),ct);
                try
                {
                    void ShowHash(long n)=>DownloadVerification?.Invoke(item.Path,(int)Math.Min(100,n*100/Math.Max(1,item.Size)));
                    if(await HashAsync(stage,ct,ShowHash)!=item.Sha)throw new InvalidDataException("SHA256 不一致");
                }
                finally { DownloadVerification?.Invoke(item.Path,-1); }
                progress(item.Size);
                return;
            }
            catch(Exception e)when(e is not OutOfMemoryException && !ct.IsCancellationRequested)
            {
                if(e is InvalidDataException && File.Exists(stage))File.Delete(stage);
                if(attempt>=3)throw;
                await Task.Delay(700<<attempt,ct);
            }
        }
    }
    internal async Task InstallAsync(List<CloudFile> changes,Func<bool> busy,Action<long,long> progress,CancellationToken ct)
    {
        if(changes.Count==0)return;
        if(busy())throw new InvalidOperationException("请先退出游戏");
        Directory.CreateDirectory(Safe(".cqyh/partials"));
        using var gate=new FileStream(Safe(".cqyh/install.lock"),FileMode.OpenOrCreate,FileAccess.Write,FileShare.None);
        var index=await LocateAsync(changes,ct);
        var todo=changes.Select((item,i)=>(item,i,stage:Safe(".cqyh/partials/"+item.Sha+"-"+Convert.ToHexString(SHA256.HashData(System.Text.Encoding.UTF8.GetBytes(item.Path)))[..16]+".part"))).ToList();
        var total=changes.Sum(x=>x.Size);
        var ready=new long[changes.Count];
        long written=0;
        foreach(var row in todo)if(File.Exists(row.stage))written+=ready[row.i]=Math.Min(row.item.Size,new FileInfo(row.stage).Length);
        if(new DriveInfo(Path.GetPathRoot(root)!).AvailableFreeSpace<total-written+256L*1024*1024)
            throw new IOException("磁盘空间不足");
        var clock=System.Diagnostics.Stopwatch.StartNew();
        progress(written,total);
        await Parallel.ForEachAsync(todo,new ParallelOptions{MaxDegreeOfParallelism=3,CancellationToken=ct},async(row,token)=>
        {
            await DownloadAsync(row.item,index[row.item.Source],row.stage,bytes=>{
                lock(ready)
                {
                    written+=bytes-ready[row.i];ready[row.i]=bytes;
                    if(clock.ElapsedMilliseconds>=180){progress(written,total);clock.Restart();}
                }
            },token);
        });
        progress(total,total);
        ct.ThrowIfCancellationRequested();
        if(busy())throw new InvalidOperationException("请先退出游戏");
        var backup=".cqyh/backups/"+DateTime.UtcNow.ToString("yyyyMMdd-HHmmss")+"-"+Guid.NewGuid().ToString("N")[..6]+"/";
        var applied=new Stack<(string,string?,string)>();
        try
        {
            foreach(var row in todo)
            {
                ct.ThrowIfCancellationRequested();
                string target=Safe(row.item.Path);
                Directory.CreateDirectory(Path.GetDirectoryName(target)!);
                string? old=null;
                if(File.Exists(target))
                {
                    old=Safe(backup+row.item.Path);
                    Directory.CreateDirectory(Path.GetDirectoryName(old)!);
                    File.Replace(row.stage,target,old);
                }
                else File.Move(row.stage,target);
                applied.Push((target,old,row.stage));
            }
        }
        catch
        {
            while(applied.TryPop(out var row))
                if(row.Item2==null)File.Move(row.Item1,row.Item3);
                else File.Replace(row.Item2,row.Item1,row.Item3);
            throw;
        }
    }
}

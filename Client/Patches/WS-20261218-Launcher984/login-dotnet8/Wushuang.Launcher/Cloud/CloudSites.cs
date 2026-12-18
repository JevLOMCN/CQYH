using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;
namespace Wushuang.Launcher;

internal sealed class CloudAddress(string url,string? code,string folder)
{
    internal readonly string Url=url;
    internal readonly string? Code=code;
    internal readonly string Prefix=folder.Length==0?"":folder+"/";
    internal static CloudAddress Parse(JsonElement x)
    {
        var url=x.GetProperty("cloudUrl").GetString()!.Trim().TrimEnd('/');
        var code=x.GetProperty("password").GetString()?.Trim()??"";
        var folder=x.GetProperty("rootDirectory").GetString()!.Trim().Replace('\\','/').Trim('/');
        if(!Regex.IsMatch(url,@"^https://(?:www\.)?ilanzou\.com/s/[a-zA-Z0-9_-]{1,64}\z",RegexOptions.CultureInvariant)
            ||code.Length>128||code.Any(char.IsControl)||folder.Length>240||
            (folder.Length>0&&folder.Split('/').Any(p=>p is "" or "." or ".." || p.Trim()!=p || p.IndexOfAny(Path.GetInvalidFileNameChars())>=0)))
            throw new InvalidDataException();
        return new(url,code==""?null:code,folder);
    }
}
internal sealed class SiteConfigException : Exception {}
internal sealed class ShareCodeException : Exception {}
internal sealed class CloudSites(long revision,CloudAddress primary,CloudAddress? backup)
{
    internal long Revision {get;}=revision;
    internal CloudAddress Primary {get;}=primary;
    internal CloudAddress? Backup {get;}=backup;
    internal static CloudSites Read(byte[] bytes)
    {
        if(bytes.Length>16384)throw new InvalidDataException();
        using var doc=JsonDocument.Parse(bytes);
        var env=doc.RootElement;
        var data=env.GetProperty("signed");
        using var key=ECDsa.Create();
        key.ImportSubjectPublicKeyInfo(Convert.FromBase64String(PublisherKey.Public),out _);
        if(!key.VerifyData(Encoding.UTF8.GetBytes("CQYH-SITES-1\n"+data.GetRawText()),
            env.GetProperty("signature").GetBytesFromBase64(),HashAlgorithmName.SHA256))
            throw new CryptographicException();
        var rev=data.GetProperty("revision").GetInt64();
        if(data.GetProperty("schema").GetInt32()!=1||rev<=0)throw new InvalidDataException();
        return new(rev,CloudAddress.Parse(data),data.TryGetProperty("backup",out var alt)&&alt.ValueKind!=JsonValueKind.Null?CloudAddress.Parse(alt):null);
    }
    internal static async Task<CloudSites> LoadAsync(Uri list,string root,CancellationToken ct)
    {
        try
        {
            using var timeout=CancellationTokenSource.CreateLinkedTokenSource(ct);
            timeout.CancelAfter(TimeSpan.FromSeconds(8));
            using var http=new HttpClient(new HttpClientHandler{AllowAutoRedirect=false,UseCookies=false}){MaxResponseContentBufferSize=16384};
            http.DefaultRequestHeaders.CacheControl=new(){NoCache=true};
            var raw=await http.GetByteArrayAsync(new Uri(list,"cloud.json"),timeout.Token);
            var sites=Read(raw);
            string last=CloudPlan.Target(root,".cqyh/cloud.json");
            if(File.Exists(last))
            {
                var previous=await File.ReadAllBytesAsync(last,ct);
                if(previous.SequenceEqual(raw))return sites;
                if(Read(previous).Revision>=sites.Revision)throw new InvalidDataException();
            }
            Directory.CreateDirectory(Path.GetDirectoryName(last)!);
            string tmp=CloudPlan.Target(root,".cqyh/"+Guid.NewGuid().ToString("N"));
            await File.WriteAllBytesAsync(tmp,raw,ct);
            File.Move(tmp,last,true);
            return sites;
        }
        catch(Exception e) when(e is not OutOfMemoryException && !ct.IsCancellationRequested){throw new SiteConfigException();}
    }
}

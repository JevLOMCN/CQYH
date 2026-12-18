using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using Wushuang.Launcher.Core;
using LanzouDownloader.Models;

namespace Wushuang.Launcher;
internal sealed record CloudFile(string Path,string Source,long Size,string Sha);
internal sealed record CloudPlan(long Revision,Version Version,CloudFile Launcher,List<CloudFile> Files)
{
    internal const string Index="cqyh-update.json";
    internal const string Component="CQYHData/bootstrap.zip";
    internal static readonly StringComparer Eq=StringComparer.OrdinalIgnoreCase;
    internal static string Target(string root,string path)
    {
        if(path.Contains('\\')||path.Split('/').Any(s=>s is "" or "." or "..")||path.Length>225)
            throw new InvalidDataException("路径无效");
        return ClientUpdateService.ResolveTarget(root,Path.GetDirectoryName(path)??"",Path.GetFileName(path));
    }
    internal static CloudPlan Read(byte[] raw,string root)
    {
        using var doc=JsonDocument.Parse(raw);
        var envelope=doc.RootElement;
        var data=envelope.GetProperty("signed");
        using var key=ECDsa.Create();
        key.ImportSubjectPublicKeyInfo(Convert.FromBase64String(PublisherKey.Public),out _);
        if(!key.VerifyData(Encoding.UTF8.GetBytes("CQYH-CLOUD-1\n"+data.GetRawText()),
            envelope.GetProperty("signature").GetBytesFromBase64(),HashAlgorithmName.SHA256))
            throw new CryptographicException("更新清单签名错误");
        if(data.GetProperty("schema").GetInt32()!=1||data.GetProperty("share").GetString()!=Share.Channel)throw new InvalidDataException();
        var rev=data.GetProperty("revision").GetInt64();
        if(rev<1)throw new InvalidDataException();
        var seen=new HashSet<string>(Eq);
        var result=new List<CloudFile>();
        CloudFile Parse(JsonElement x,bool launcher)
        {
            string path=launcher?"launcher":x.GetProperty("path").GetString()!;
            var item=new CloudFile(path,x.GetProperty("source").GetString()!,x.GetProperty("size").GetInt64(),x.GetProperty("sha256").GetString()!);
            if(item.Size<0 || item.Size>64L*1024*1024*1024 || item.Sha.Length!=64 ||
               !item.Sha.All(Uri.IsHexDigit)||item.Sha!=item.Sha.ToUpperInvariant()||!item.Source.StartsWith("cqyh/",StringComparison.Ordinal))
                throw new InvalidDataException("无效文件信息");
            Target(root,item.Source);
            if(!launcher)
            {
                if(!seen.Add(Target(root,path)) || !(path.StartsWith("Engine/",StringComparison.Ordinal) ||
                    path.StartsWith("Binaries/",StringComparison.Ordinal)||path.StartsWith("MMOGame/",StringComparison.Ordinal)
                    ||path is Component or "CliV.ini" or "LocalVersion.xml" or "zlibwapi.dll" or "zlibwapid.dll" or "ZlibWrap.dll"))
                    throw new InvalidDataException("重复或未允许的目标");
            }
            return item;
        }
        var launch=data.GetProperty("launcher");
        var version=Version.Parse(launch.GetProperty("version").GetString()!);
        var self=Parse(launch,true);
        if(self.Size is <1 or >536870912||version.Build<0||version.Revision!=-1)throw new InvalidDataException();
        foreach(var file in data.GetProperty("files").EnumerateArray())result.Add(Parse(file,false));
        foreach(var must in new[]{Component,"Binaries/Win64/MMOGame-Win64-Shipping.exe","Binaries/Win64/libcrypto-1_1-x64.dll","MMOGame/Config/00000.pak"})
            if(!seen.Contains(Target(root,must)))throw new InvalidDataException("清单不完整");
        return new(rev,version,self,result);
    }
}

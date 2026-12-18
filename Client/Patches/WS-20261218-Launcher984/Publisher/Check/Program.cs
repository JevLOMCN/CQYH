using Wushuang.Launcher;
using System.Text;

using var timeout=new CancellationTokenSource(TimeSpan.FromMinutes(15));
var ct=timeout.Token;
try
{
 var path=Path.GetFullPath(args[0]);
 var raw=File.ReadAllBytes(path);
 var plan=CloudPlan.Read(raw,Path.GetDirectoryName(path)!);
 Console.WriteLine($"本地清单验签通过。批次 {plan.Revision}，客户端 {plan.Files.Count} 项，登录器 {plan.Version}。");
 if(args.Contains("--offline"))return 0;
 var sites=CloudSites.Read(File.ReadAllBytes(args[1]));
 using var share=new Share(args.Contains("--backup")?sites.Backup??throw new InvalidDataException():sites.Primary);
 if(args.Contains("--verify-config")){Console.WriteLine("地址配置验签通过");return 0;}
 var rows=await share.ListAsync(new(CloudPlan.Eq),ct);
 var meta=rows.SingleOrDefault(x=>x.RelativePath==CloudPlan.Index);
 if(meta==null)Console.WriteLine("未找到根目录清单，请确认所分享的目录。");
 if(meta==null)throw new Exception("分享根目录缺少 cqyh-update.json");
 using var resp=await share.OpenAsync(meta,0,ct);
 resp.EnsureSuccessStatusCode();
 await using var s=await resp.Content.ReadAsStreamAsync(ct);
 byte[] buf=new byte[raw.Length+1];
 var len=await s.ReadAtLeastAsync(buf,buf.Length,false,ct);
 if(len!=raw.Length||!raw.AsSpan().SequenceEqual(buf.AsSpan(0,len)))throw new Exception("线上清单与本地不一致");
 Console.WriteLine("蓝奏清单匹配，检查文件路径…");
 var install=new CloudInstall(Path.GetDirectoryName(path)!,share);
 var all=plan.Files.Append(plan.Launcher).ToList();
 var map=await install.LocateAsync(all,ct);
 Console.WriteLine($"找到 {map.Count} 个文件。抽查实际下载…");
 var small=plan.Files.Where(p=>p.Size>0).OrderBy(p=>p.Size).First();
 var tmp=Path.Combine(Path.GetTempPath(),Guid.NewGuid().ToString("N")+".part");
 try{await install.DownloadAsync(small,map[small.Source],tmp,_=>{},ct);}
 finally{if(File.Exists(tmp))File.Delete(tmp);}
 Console.WriteLine("通过。已核对清单、路径和一个小文件的 SHA256，玩家端安装时逐个校验文件。");
 return 0;
}
catch(Exception e){Console.Error.WriteLine("检查失败，请核对网络、分享权限、清单和文件路径。"+e.GetType().Name);return 1;}


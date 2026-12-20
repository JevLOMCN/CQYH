using System.Diagnostics;

using System.Security.Cryptography;

using System.Text;


using Wushuang.Launcher.Core;



namespace Wushuang.Launcher;



/// <summary>Own C++ realm adapter. Credentials only cross an inherited stdin pipe.</summary>

internal sealed class RealmLoginRejectedException : Exception { }

internal static class SwvenCppAdapter

{

    public static bool IsSupported(string root) =>
        !string.IsNullOrWhiteSpace(root) && ShippingApproval.IsSupported(Path.Combine(root, ShippingApproval.RelativePath));

    public static Task<bool> IsSupportedAsync(string root, CancellationToken ct)
    {
        var path = Path.Combine(root, ShippingApproval.RelativePath);
        return ShippingApproval.IsSupportedAsync(path, path + ".sig", ct);
    }

        const int size=551801, fn=15396489, paySize=499574, payFn=15398624;
    private static string Validate(string value)
        {
            if(string.IsNullOrWhiteSpace(value))return "";
            if(!Uri.TryCreate(value,UriKind.Absolute,out var u)||u.Scheme is not ("http" or "https")||
               u.Host.Length==0||u.UserInfo.Length!=0||value.Any(c=>char.IsControl(c)||c=='"')||
               u.AbsoluteUri.Length>2048 || u.AbsoluteUri.Any(c=>c>127))
                throw new InvalidDataException("客服或充值地址无效。");
            return u.AbsoluteUri;
        }

    private static void FillMenus(byte[] data,string supportUrl,string payUrl,bool previous=false)
    {
        void Put(int at,int val)=>System.Buffers.Binary.BinaryPrimitives.WriteInt32LittleEndian(data.AsSpan(at),val);
        void SetUrl(int export,int body,string dest){
            var footer=data.AsSpan(body+2115,20).ToArray();
            if(dest.Length==0){
                // Return immediately (Return, Nothing, EndOfScript); never reuse another realm's URL.
                Array.Clear(data,body+48,2135-48);
                Put(export,66);Put(body+40,3);Put(body+44,3);
                Array.Copy(footer,2,data,body+48,18);
                return;
            }
            var url=Encoding.ASCII.GetBytes(dest);int n=url.Length;
            Put(export,87+n);Put(body+40,36+n);Put(body+44,24+n);
            System.Buffers.Binary.BinaryPrimitives.WriteUInt16LittleEndian(data.AsSpan(body+54),(ushort)(12+n));
            Array.Clear(data,body+67,2068);
            url.CopyTo(data,body+67);footer.CopyTo(data,body+67+n);
        }
        if(previous){SetUrl(552643,15398820,supportUrl);SetUrl(500416,15400955,payUrl);}
        else{SetUrl(size,fn,supportUrl);SetUrl(paySize,payFn,payUrl);}
    }

    // Only a known signed base can be represented by a locally generated menu.
    // Re-create both functions, including lengths, footers and padding, byte for byte.
    internal static async Task<bool> MatchesMenuAsync(CloudFile item,string path,CancellationToken ct)
    {
        if(item.Path!="MMOGame/CookedPC/00045.pak" || item.Size!=391868876 ||
           item.Sha!="B8A07492E5E8577142FAC92D8B85FFBFEE7E9BF619A8D317D742CFB22F2831BF")return false;
        await using var file=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.Read,262144,true);
        if(file.Length!=item.Size)return false;
        var encoded=new byte[15403093];
        file.Position=376416447;
        await file.ReadExactlyAsync(encoded,ct).ConfigureAwait(false);
        var actual=SwvenPakArchive.Transform(encoded,"MMOGame.u",false);
        string ReadUrl(int export,int body){
            int length=System.Buffers.Binary.BinaryPrimitives.ReadInt32LittleEndian(actual.AsSpan(export));
            if(length==66)return "";
            if(length<95||length>2135)throw new InvalidDataException();
            return Validate(Encoding.ASCII.GetString(actual,body+67,length-87));
        }
        // Validate the exact old generated menu too, before migrating it at launch.
        // Do not accept arbitrary changes in either script or the rest of the archive.
        bool Matches(bool previous){
            var resource=previous?"ClassicMenusRC4e.bin":"ClassicMenus.bin";
            using var template=typeof(SwvenCppAdapter).Assembly.GetManifestResourceStream("Wushuang.Launcher.Assets."+resource)!;
            if(template.Length!=encoded.Length)return false;
            var expected=new byte[encoded.Length];
            template.ReadExactly(expected);
            try{
                FillMenus(expected,ReadUrl(previous?552643:size,previous?15398820:fn),
                    ReadUrl(previous?500416:paySize,previous?15400955:payFn),previous);
            }catch(InvalidDataException){return false;}
            return actual.AsSpan().SequenceEqual(expected);
        }
        if(!Matches(false)&&!Matches(true))return false;
        // All bytes outside the member must match the corresponding signed release.
        file.Position=0;
        async Task<string> Digest(long left){
            using var hash=IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
            var buffer=new byte[524288];
            while(left>0){
                int count=(int)Math.Min(buffer.Length,left);
                await file.ReadExactlyAsync(buffer.AsMemory(0,count),ct).ConfigureAwait(false);
                hash.AppendData(buffer,0,count);
                left-=count;
            }
            return Convert.ToHexString(hash.GetHashAndReset());
        }
        if(await Digest(376416447).ConfigureAwait(false)!="CAA85DE44AA4F135774CD6589FBB746E98878939D6CD643B2C8A090F48C76E3F")return false;
        file.Position+=encoded.Length;
        return await Digest(file.Length-file.Position).ConfigureAwait(false)=="65E15B34B94FAA82511E50F32328984CC24EAF1B683F138A18C67263526D7B24";
    }
    // Each menu entry is a script LaunchURL literal. Treat both as one atomic update.
    private static void SyncMenuSupport(string root,string value,string recharge,Action<string> log,CancellationToken ct)
    {
        var supportUrl=Validate(value);
        var payUrl=Validate(recharge);
        const string member="MMOGame.u";
        var pak=Path.GetFullPath(Path.Combine(root,"MMOGame","CookedPC","00045.pak"));
        if ((File.GetAttributes(pak)&FileAttributes.ReparsePoint)!=0 ||
            (File.GetAttributes(Path.GetDirectoryName(pak)!)&FileAttributes.ReparsePoint)!=0)
            throw new InvalidDataException("菜单资源路径经过链接。");
        byte[] Read(string path) {
            using var archive=new SwvenPakArchive(path);
            return archive.Read(member)??throw new InvalidDataException("缺少客服菜单资源。");
        }
        static string Hash(byte[] b)=>Convert.ToHexString(SHA256.HashData(b));
        var current=Read(pak);
        using var stream=typeof(SwvenCppAdapter).Assembly.GetManifestResourceStream("Wushuang.Launcher.Assets.ClassicMenus.bin")!;
        var data=new byte[checked((int)stream.Length)];
        stream.ReadExactly(data);
        if(Hash(data)!="256110B03F0844E31108BD741EACC7382ED270ADCBC96FE793443C6D30DF432A")throw new InvalidDataException("菜单模板校验失败。");
        if(Hash(current)!="8EED157527AD97134E9C8EB48934EEC84B96DCC36C6F01BD487CDB52611A6E62"){
            var prior=SwvenPakArchive.Transform(current,member,false);
            if(prior.Length!=data.Length)throw new InvalidDataException("菜单资源版本不匹配。");
            var legacy=(byte[])prior.Clone();
            Array.Clear(legacy,555485,4);
            Array.Clear(legacy,15400955,2135);
            if(Hash(legacy)!="15C3D02BB9A78E94ABD4BBCC54276E06A6A1AC38EC751B4D37D0D216AFA37ADD"){
                bool SameTemplate(byte[] model,int s,int ps,int f,int pf){
                    var copy=(byte[])prior.Clone();
                    foreach(var i in new[]{s,ps})Array.Copy(model,i,copy,i,4);
                    foreach(var i in new[]{f,pf})Array.Copy(model,i,copy,i,2135);
                    return copy.AsSpan().SequenceEqual(model);
                }
                if(!SameTemplate(data,size,paySize,fn,payFn)){
                    using var oldStream=typeof(SwvenCppAdapter).Assembly.GetManifestResourceStream("Wushuang.Launcher.Assets.ClassicMenusRC4e.bin")!;
                    var oldModel=new byte[data.Length];
                    oldStream.ReadExactly(oldModel);
                    if(Hash(oldModel)!="B1B4440EF711FF092196D42AE47C852C3F7D42C41047938D49031AA5FB084174" || !SameTemplate(oldModel,552643,500416,15398820,15400955))
                        throw new InvalidDataException("客户端脚本已变更，已保留原包。");
                }
            }
        }
        FillMenus(data,supportUrl,payUrl);
        var updated=SwvenPakArchive.Transform(data,member,true);
        if(current.AsSpan().SequenceEqual(updated))return;
        if(GameInstanceLimit.Default.CountRunning()>0)throw new InvalidOperationException("客服或充值地址有变更，请关闭游戏后重新启动。");
        ct.ThrowIfCancellationRequested();
        var temp=pak+".support-"+Guid.NewGuid().ToString("N");
        try {
            File.Copy(pak,temp);
            // Keep the signed layout stable across changes to the support URL.
            using(var file=new FileStream(temp,FileMode.Open,FileAccess.ReadWrite,FileShare.None)){
                const long offset=376416447;
                if(file.Length!=391868876 || current.Length!=updated.Length)
                    throw new InvalidDataException("菜单资源版本不匹配，请使用配套的 00045.pak。");
                var old=new byte[current.Length];
                file.Position=offset;file.ReadExactly(old);
                if(!old.AsSpan().SequenceEqual(current))throw new InvalidDataException("菜单资源位置不匹配。");
                file.Position=offset;file.Write(updated);file.Flush(true);
            }
            if(!Read(temp).AsSpan().SequenceEqual(updated)||!Read(pak).AsSpan().SequenceEqual(current))
                throw new IOException("在线菜单资源写入校验失败。");
            ct.ThrowIfCancellationRequested();
            File.Replace(temp,pak,pak+".support-backup");
            log("在线客服和账号充值已同步列表配置。");
        } finally {if(File.Exists(temp))File.Delete(temp);}
    }
    public static async Task<(Process Adapter, string Output)> StartAsync(string root, ServerEndpoint accountServer,

        GameServer server, string account, string password, Action<string> log, CancellationToken ct, string supportUrl = "", string rechargeUrl = "", LaunchStatus? status = null)

    {

        status ??= new LaunchStatus();
        status.Step = LaunchStep.Credentials;
        AccountSession.ValidateCredentials(account, password);

        ct.ThrowIfCancellationRequested();

        GameInstanceLimit.Default.EnsureCanStart();
        status.Step = LaunchStep.Cache;
        var runtime = await SwvenBootstrap.PrepareAsync(root, log, ct, status);
        status.Step = LaunchStep.Session;

        foreach (var file in new[] { "Launcher.exe", "SwvenLoginTrace.dll", "SwvenRoleDispatchTrace.dll",

                     "original-network-public.json", "swven-server-table.zlib", "profile.ini", "components/CQYHHook.dll" })

            if (!File.Exists(Path.Combine(runtime, file)))

                throw new FileNotFoundException("内置适配组件缺失，请重新获取登录器。", file);

        var output = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "CQYHLauncher", "Sessions", Guid.NewGuid().ToString("N"));

        Directory.CreateDirectory(output);

        var start = new ProcessStartInfo(Path.Combine(runtime, "Launcher.exe"))

        {

            WorkingDirectory = runtime, UseShellExecute = false, CreateNoWindow = true,

            RedirectStandardInput = true, RedirectStandardOutput = true, RedirectStandardError = true,

            StandardInputEncoding = new UTF8Encoding(false),

            StandardOutputEncoding = Encoding.UTF8, StandardErrorEncoding = Encoding.UTF8

        };

        status.Step = LaunchStep.Path;
        var sessionRoot = await ClientLaunchPath.ResolveAsync(root, log, ct);
        var sessionOutput = output;
        if (!Directory.Exists(sessionOutput)) throw new DirectoryNotFoundException("无法定位本次客户端日志目录。");
        start.ArgumentList.Add("--session");

        start.ArgumentList.Add(sessionRoot);

        start.ArgumentList.Add(sessionOutput);

        // The list supplies the actual Gate WS port. Never silently select a different realm.

        // Optional installation-specific override. An empty file follows the realm list.
        status.Step = LaunchStep.Menu;
        var supportFile = Path.Combine(root, "OnlineSupport.txt");
        if (string.IsNullOrWhiteSpace(supportUrl) && File.Exists(supportFile))
        {
            var url = File.ReadAllText(supportFile, System.Text.Encoding.UTF8).Trim();
            if (url.Length > 0)
            {
                if (url.Length > 2048 || url.Any(c => char.IsControl(c) || c == '"') ||
                    !Uri.TryCreate(url, UriKind.Absolute, out var parsed) ||
                    parsed.Scheme is not ("http" or "https") || string.IsNullOrEmpty(parsed.Host) ||
                    !string.IsNullOrEmpty(parsed.UserInfo))
                    throw new InvalidDataException("OnlineSupport.txt 需要填写一行有效的 HTTP 或 HTTPS 客服网址。");
                supportUrl = parsed.AbsoluteUri;
            }
        }
        SyncMenuSupport(root,supportUrl,rechargeUrl,log,ct);
        status.Step = LaunchStep.Session;
        var payload = LauncherSessionJson.Encode(account, password, sessionRoot, accountServer.ToString(),
            supportUrl, rechargeUrl, server.Endpoint.ToString(),
            string.IsNullOrWhiteSpace(server.DisplayName) ? server.Name : server.DisplayName,
            string.Join(" - ", new[] { server.Group, server.Name }.Where(x => !string.IsNullOrWhiteSpace(x)).Select(x => x.Trim())));

        status.Step = LaunchStep.Process;
        var process = Process.Start(start) ?? throw new IOException("无法启动新版适配组件。");

        var ready = new TaskCompletionSource(TaskCreationOptions.RunContinuationsAsynchronously);

        status.Step = LaunchStep.Login;
        var streams = GameSessionOutput.ObserveAsync(process.StandardOutput, process.StandardError, ready, status);
        try
        {
            using (var input = process.StandardInput)
                await input.WriteAsync(payload);
            await ready.Task.WaitAsync(TimeSpan.FromSeconds(60));
        }
        catch
        {
            _ = GameSessionOutput.ReleaseFailedAsync(process, streams);
            throw;
        }

        log("正在启动游戏…");

        return (process, output);

    }

}


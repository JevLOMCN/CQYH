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

    // ASOpenSupportWeb uses its own URL string in MMOGame.u. The two edited
    // LZO blocks are literal-only. The export and its reserved tail can change
    // without moving any other function or editing the recharge URL.
    private static void SyncMenuSupport(string root,string value,Action<string> log,CancellationToken ct)
    {
        if (string.IsNullOrWhiteSpace(value)) return;
        if (!Uri.TryCreate(value,UriKind.Absolute,out var u) || u.Scheme is not ("http" or "https") ||
            u.Host.Length==0 || u.UserInfo.Length!=0 || value.Any(c=>char.IsControl(c)||c=='"') ||
            u.AbsoluteUri.Length>2048 || u.AbsoluteUri.Any(c=>c>127))
            throw new InvalidDataException("客服中心地址无效。");
        const string member="MMOGame.u";
        const int size=555485, fn=15400955;
        var pak=Path.GetFullPath(Path.Combine(root,"MMOGame","CookedPC","00045.pak"));
        if ((File.GetAttributes(pak)&FileAttributes.ReparsePoint)!=0 ||
            (File.GetAttributes(Path.GetDirectoryName(pak)!)&FileAttributes.ReparsePoint)!=0)
            throw new InvalidDataException("客服资源路径经过链接。");
        byte[] Read(string path) {
            using var archive=new SwvenPakArchive(path);
            return archive.Read(member)??throw new InvalidDataException("缺少客服菜单资源。");
        }
        static string Hash(byte[] b)=>Convert.ToHexString(SHA256.HashData(b));
        var current=Read(pak);
        using var stream=typeof(SwvenCppAdapter).Assembly.GetManifestResourceStream("Wushuang.Launcher.Assets.SupportMenu.bin")!;
        var data=new byte[checked((int)stream.Length)];
        stream.ReadExactly(data);
        if(Hash(data)!="2334BEEF4B50B40665CCAB7483F3FD507B25F6DDA9E46C383712512191EC3616")
            throw new InvalidDataException("客服资源模板校验失败。");
        if(Hash(current)!="8EED157527AD97134E9C8EB48934EEC84B96DCC36C6F01BD487CDB52611A6E62"){
            var prior=SwvenPakArchive.Transform(current,member,false);
            if(prior.Length!=data.Length)throw new InvalidDataException("客户端客服资源版本不匹配，已保留原包。");
            Array.Copy(data,size,prior,size,4);
            Array.Copy(data,fn,prior,fn,2135);
            if(!prior.AsSpan().SequenceEqual(data))throw new InvalidDataException("客户端脚本已变更，已保留原包。");
        }
        var url=Encoding.ASCII.GetBytes(u.AbsoluteUri);
        int n=url.Length;
        void Put(int at,int val)=>System.Buffers.Binary.BinaryPrimitives.WriteInt32LittleEndian(data.AsSpan(at),val);
        Put(size,87+n); Put(fn+40,36+n); Put(fn+44,24+n);
        System.Buffers.Binary.BinaryPrimitives.WriteUInt16LittleEndian(data.AsSpan(fn+54),(ushort)(12+n));
        var tail=data.AsSpan(fn+67+2048,20).ToArray();
        Array.Clear(data,fn+67,2068);
        url.CopyTo(data,fn+67); tail.CopyTo(data,fn+67+n);
        var updated=SwvenPakArchive.Transform(data,member,true);
        if(current.AsSpan().SequenceEqual(updated))return;
        if(GameInstanceLimit.Default.CountRunning()>0)throw new InvalidOperationException("客服地址有变更，请关闭游戏后重新启动。");
        ct.ThrowIfCancellationRequested();
        var temp=pak+".support-"+Guid.NewGuid().ToString("N");
        try {
            File.Copy(pak,temp);
            // Keep the signed layout stable across changes to the support URL.
            using(var file=new FileStream(temp,FileMode.Open,FileAccess.ReadWrite,FileShare.None)){
                const long offset=376416447;
                if(file.Length!=391868876 || current.Length!=updated.Length)
                    throw new InvalidDataException("客服资源版本不匹配，请使用配套的 00045.pak。");
                var old=new byte[current.Length];
                file.Position=offset;file.ReadExactly(old);
                if(!old.AsSpan().SequenceEqual(current))throw new InvalidDataException("客服资源位置不匹配。");
                file.Position=offset;file.Write(updated);file.Flush(true);
            }
            if(!Read(temp).AsSpan().SequenceEqual(updated)||!Read(pak).AsSpan().SequenceEqual(current))
                throw new IOException("在线客服资源写入校验失败。");
            ct.ThrowIfCancellationRequested();
            File.Replace(temp,pak,pak+".support-backup");
            log("顶部在线客服已同步列表配置。");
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
        SyncMenuSupport(root,supportUrl,log,ct);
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


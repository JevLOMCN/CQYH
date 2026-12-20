using Wushuang.Launcher.Core;

using System.Net.Sockets;

using System.Text;

using System.Security.Cryptography;

using System.Text.RegularExpressions;



Encoding.RegisterProvider(CodePagesEncodingProvider.Instance);

Console.OutputEncoding=Encoding.UTF8;

try {

if(args.Length==1&&args[0]=="--dual-start-self-check"){await DualLaunchChecks.Run();return;}

if(args.Length==2&&args[0]=="--stop-owned"){

 var ownDir=Path.GetFullPath(args[1]);var ownPid=int.Parse(File.ReadAllText(Path.Combine(ownDir,"owned-client.pid")));

 using var ownProcess=System.Diagnostics.Process.GetProcessById(ownPid);

 if(!string.Equals(ownProcess.MainModule?.FileName,Path.Combine(OwnedClientDirectory.Read(ownDir),"Binaries","Win64","MMOGame-Win64-Shipping.exe"),StringComparison.OrdinalIgnoreCase)

  ||!ownProcess.Modules.Cast<System.Diagnostics.ProcessModule>().Any(m=>m.ModuleName=="SwvenLoginTrace.dll"))throw new InvalidOperationException("Only the owned diagnostic child may be stopped");

 OwnedReflection.Run(ownDir);

 using var ownMeta=System.Text.Json.JsonDocument.Parse(File.ReadAllText(Path.Combine(ownDir,"reflection-metadata.json")));

 if(ownMeta.RootElement.GetProperty("pid").GetInt32()!=ownPid||ownMeta.RootElement.GetProperty("currentState").GetInt32() is not (1 or 2))throw new InvalidOperationException("Only the observed Login/Selecting diagnostic is permitted");

 ownProcess.Kill();await ownProcess.WaitForExitAsync();Console.WriteLine("Owned login-state diagnostic stopped; launcher restores its INI; no server touched.");return;

}

if(args.Length==2&&args[0]=="--observe-owned"){

 var ownedOutput=Path.GetFullPath(args[1]);await OwnedCodeDump.ProtocolState(ownedOutput);OwnedReflection.Run(ownedOutput);await OwnedCodeDump.RoleBoundary(ownedOutput);return;

}

if(args.Length==2&&args[0]=="--reflection-owned"){OwnedReflection.Run(Path.GetFullPath(args[1]));return;}

if(args.Length==2&&args[0]=="--codec-public-fixture"){

 var fixtureOutput=Path.GetFullPath(args[1]);if(Directory.Exists(fixtureOutput))throw new IOException("Use a new fixture output directory");Directory.CreateDirectory(fixtureOutput);

 using var fixtureCodec=new RsaFrameCodec();fixtureCodec.VerifySelf();File.WriteAllBytes(Path.Combine(fixtureOutput,"public.der"),fixtureCodec.PublicDer);File.WriteAllBytes(Path.Combine(fixtureOutput,"empty-1004.bin"),fixtureCodec.SignFrame(1004,new byte[1359]));return;

}

if(args.Length==2&&args[0]=="--protocol-owned"){await OwnedCodeDump.ProtocolState(Path.GetFullPath(args[1]));return;}

if(args.Length==2&&args[0]=="--public-key-locations"){await OwnedCodeDump.PublicKeyLocations(Path.GetFullPath(args[1]));return;}

if(args.Length==2&&args[0]=="--public-key-private-locations"){await OwnedCodeDump.PublicKeyLocations(Path.GetFullPath(args[1]),true);return;}

if(args.Length==1&&args[0]=="--codec-self-check"){using var checkCodec=new RsaFrameCodec();checkCodec.VerifySelf();Console.WriteLine("RSA1024 PKCS1 type1 block boundaries1/116/117/118/349/1359 passed; private key remained in memory.");return;}

if(args.Length==2&&args[0]=="--dump-owned"){

    await OwnedCodeDump.Run(Path.GetFullPath(args[1]));return;

}

bool userSession=args.Length==3&&args[0]=="--session";

SessionRequest? request=null;

if(userSession){

 Console.InputEncoding=Encoding.UTF8;

 request=System.Text.Json.JsonSerializer.Deserialize<SessionRequest>(await Console.In.ReadToEndAsync())??throw new InvalidDataException("缺少登录资料。");

 request.Profile.Validate();

 if(string.IsNullOrWhiteSpace(request.Account)||request.Account.Length>128||request.Password.Length is <1 or >128||(request.Account+request.Password).Any(c=>char.IsControl(c)||c=='/'))throw new ArgumentException("账号或密码格式不正确。");

}

if(!userSession&&((args.Length!=3&&!(args.Length==4&&(args[0] is "--fixture-canonical" or "--fixture-scene")))||(args[0]!="--fixture"&&args[0]!="--fixture-bit15"&&args[0]!="--fixture-ui"&&args[0]!="--fixture-ui-zero-prefix"&&args[0]!="--fixture-canonical"&&args[0]!="--fixture-scene")))throw new ArgumentException("Launcher --fixture[|-bit15|-ui|-ui-zero-prefix|-canonical|-scene] <new-client-root> <existing-output-dir> [own-account.dpapi]");

var root=Path.GetFullPath(args[1]);var output=Path.GetFullPath(args[2]);

var launchProfile=request?.Profile??new LauncherProfile();launchProfile.Validate();

var accountEndpoint=ServerEndpoint.Parse(launchProfile.AccountEndpoint);var backendEndpoint=ServerEndpoint.Parse(launchProfile.GameEndpoint);

bool sceneMode=userSession||args[0]=="--fixture-scene";

if(!Directory.Exists(output))throw new DirectoryNotFoundException(output);

using var startupLease=new StartupLease(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"CQYHLauncher"));

bool anotherGameRunning=System.Diagnostics.Process.GetProcessesByName("MMOGame-Win64-Shipping").Any(p=>{using(p){return true;}});

File.WriteAllText(Path.Combine(output,"client-root.txt"),root);

if(!SwvenHookProfile.TryLoad(root,out var profile))throw new InvalidDataException("内置启动配置缺失或无效，请重新获取登录器");

var shippingPath=Path.GetFullPath(Path.Combine(root,profile.GameRelativePath));
if(!string.Equals(shippingPath,Path.GetFullPath(Path.Combine(root,ShippingApproval.RelativePath)),StringComparison.OrdinalIgnoreCase)
   || !ShippingApproval.IsSupported(shippingPath))throw new InvalidDataException("游戏主程序未通过发行校验，请重新更新。");

using(var cryptoImage=File.OpenRead(Path.Combine(root,"Binaries","Win64","libcrypto-1_1-x64.dll")))if(Convert.ToHexString(SHA256.HashData(cryptoImage))!="0B53D9E91DFB4FFBD96F89350AEEC1B3C5313DCCF50A40763903F76364B0008E")throw new InvalidDataException("Exact native crypto build required");

using var log=userSession ? TextWriter.Null : new StreamWriter(Path.Combine(output,"native-launch.log"),true,Encoding.UTF8){AutoFlush=true};

var logLock=new object();

void Log(string message){lock(logLock){Console.WriteLine(message);log.WriteLine(DateTimeOffset.Now.ToString("O")+" "+message);}}

var ownCredentials=userSession?new OwnedFixtureSession.Credentials(request!.Account,request.Password):args.Length==4?OwnedFixtureSession.Load(Path.GetFullPath(args[3])):new OwnedFixtureSession.Credentials("swp"+Convert.ToHexString(RandomNumberGenerator.GetBytes(4)).ToLowerInvariant(),Convert.ToHexString(RandomNumberGenerator.GetBytes(8)));

var account=ownCredentials.Account;var password=ownCredentials.Password;

if(!userSession&&args.Length!=4)using(var registration=new TcpClient()) {

    await registration.ConnectAsync(accountEndpoint.Host,accountEndpoint.Port);

    await registration.GetStream().WriteAsync(AccountProtocol.Encode(1282,$"{account}/{password}/test/test////{backendEndpoint}"));

    var reply=await AccountProtocol.ReadAsync(registration.GetStream(),new CancellationTokenSource(10000).Token);

    if(reply.Id!=1282)throw new InvalidOperationException("Fixture registration rejected: "+reply.Id);

}

if(!userSession)OwnedFixtureSession.Save(Path.Combine(output,"own-account.dpapi"),ownCredentials);

using var auth=new TcpClient();await auth.ConnectAsync(accountEndpoint.Host,accountEndpoint.Port);

var stream=auth.GetStream();var ct=new CancellationTokenSource(15000).Token;

using var accountWriteGate=new SemaphoreSlim(1,1);

async Task SendAccount(byte[] bytes,CancellationToken token){await accountWriteGate.WaitAsync(token);try{await stream.WriteAsync(bytes,token);}finally{accountWriteGate.Release();}}



await SendAccount(AccountProtocol.Encode(1280,$"{account}/{password}/"),ct);

var login=await AccountProtocol.ReadAsync(stream,ct);if(login.Id is not (1280 or 1294))throw new InvalidOperationException("Authentication rejected: "+login.Id);

await SendAccount(AccountProtocol.Encode(1286,backendEndpoint+"/0/0"),CancellationToken.None);

var ticket=await AccountProtocol.ReadAsync(stream,ct);

if(ticket.Id!=1286||!Regex.IsMatch(ticket.Text,"^[0-9a-fA-F]{32}$"))throw new InvalidDataException("Current C++ realm must issue a real 32-hex ticket; no placeholder fallback.");

Log("账号认证通过；密码和票据不写入日志。");

var ini=Path.Combine(root,"MMOGame","Config","IP.ini");var original=File.ReadAllBytes(ini);

if(!userSession)File.Copy(ini,Path.Combine(output,"IP.ini.before"),false);

var key=BundledSwvenTables.Load();

if(key.Length!=1536)throw new InvalidDataException("Multi key length");

if(!anotherGameRunning){OwnedSwvenStartup.StartupUserProfile.Initialize(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),"My Games"),key,output,Log);OwnedSwvenStartup.StartupUiPreload.ApplyUserConfig(key,output,Log);}

int bucket=SwvenClientCrypto.BucketForFileName("IP.ini");

var decodedIni=original.Select(b=>key[bucket*256+b]).ToArray();
// Use a byte-preserving view of the original entry. Normalized URLs are ASCII.
// This copy never contains temporary loopback settings or account information.
var menuText=SupportUrlSettings.Apply(Encoding.Latin1.GetString(decodedIni),launchProfile.SupportUrl);
menuText=RechargeUrlSettings.Apply(menuText,launchProfile.RechargeUrl);
var menuIni=SwvenClientCrypto.EncryptIpIniForClient(root,Encoding.Latin1.GetBytes(menuText));
var plain=Encoding.GetEncoding(936).GetString(decodedIni);

plain=Regex.Replace(plain,"(?m)^ConnectBS=.*$","ConnectBS=FALSE");

plain=Regex.Replace(plain,"(?m)^LoginServerPort=.*$","LoginServerPort=18701");

plain=Regex.Replace(plain,"(?m)^LoginServerIP=.*$","LoginServerIP=\"127.0.0.1\"");

plain=Regex.Replace(plain,"(?m)^LoginServerName=.*$",_=>"LoginServerName=\""+launchProfile.RegionName+"\"");

plain=SupportUrlSettings.Apply(plain,launchProfile.SupportUrl);
plain=RechargeUrlSettings.Apply(plain,launchProfile.RechargeUrl);
Log("本次 list 游戏充值配置"+(string.IsNullOrEmpty(launchProfile.RechargeUrl)?"未设置，已清除旧充值地址":"已写入本次 QURL")+"；不记录网址参数。");

Log("本次 list 客服中心配置"+(string.IsNullOrEmpty(launchProfile.SupportUrl)?"未设置":"已写入本次 QURL")+"；不记录网址参数。");

// Restore temporary entry settings even when bridge binding or injection fails.

var engineIni=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),"My Games",OwnedSwvenStartup.StartupUserProfile.FolderName,"MMOGame","Config","MMOEngine.ini");

try {
if(!anotherGameRunning&&File.Exists(engineIni)){

 var beforeMovie=File.ReadAllBytes(engineIni);var movie=OwnedSwvenLogo.LaunchMovieIni.Prepare(beforeMovie,key);

 if(movie.Changed){

  File.WriteAllBytes(Path.Combine(output,"MMOEngine.ini.before"),beforeMovie);

  if(!File.ReadAllBytes(engineIni).AsSpan().SequenceEqual(beforeMovie))throw new IOException("客户端配置同时发生变化，请关闭游戏后重试。");

  string pending=engineIni+".launcher-"+Guid.NewGuid().ToString("N")+".tmp";

  File.WriteAllBytes(pending,movie.Bytes);File.Move(pending,engineIni,true);

  Log("已准备 Logo 播放配置；实际播放由原生播放器决定，其他设置保持原字节。");

 }

}

} catch(InvalidDataException){ Log("保留现有引擎配置，跳过可选片头设置。"); }
try {

startupLease.WriteEntry(ini,original,SwvenClientCrypto.EncryptIpIniForClient(root,Encoding.GetEncoding(936).GetBytes(plain)));

Log("游戏配置已准备。");

using var codec=new RsaFrameCodec();codec.VerifySelf();

using var bridge=new OwnedLoginBridge(async()=>{

    // The cold client load may exceed the30s ticket lifetime. Request a fresh

    // ticket from THIS authenticated launcher session only when its client arrives.

    await SendAccount(AccountProtocol.Encode(1286,backendEndpoint+"/0/0"),CancellationToken.None);

    var fresh=await AccountProtocol.ReadAsync(stream,new CancellationTokenSource(10000).Token);

    if(fresh.Id!=1286)throw new InvalidDataException("Fresh own-session ticket rejected");

    return fresh.Text;

},Log,codec,args[0]=="--fixture-bit15",args[0]=="--fixture-ui-zero-prefix",output,userSession||args[0] is "--fixture-canonical" or "--fixture-scene",sceneMode,backendEndpoint,()=>{startupLease.Connected(menuIni);Log("本窗口入口已接通，已恢复区服配置并保留客服中心链接，可启动第二个账号；账号票据和连接保持独立。");});

if(sceneMode)bridge.strengthen.Begin(root);
if(userSession)bridge.RouteCutNumbers(output);
var bridgeTask=bridge.Run();

var server=new GameServer("local","cpp",launchProfile.RegionName,new ServerEndpoint("127.0.0.1",18701));

var pakIdentity=SwvenPakApproval.Describe(Path.Combine(root,SwvenPakApproval.ConfigPath));

var environment=profile.BuildInjectEnvironment(server,ticket.Text);
var slotsEnabled=ClassicHooks.SupportsSlots(shippingPath);
environment["CQYH_CLASSIC_RESOURCE_SLOTS"]=slotsEnabled?"1":"0";
Log("ClassicHooks resource slots="+slotsEnabled);

environment["CQYH_SWVEN_CONFIG_PAK_SHA256"]=pakIdentity.Sha256.ToLowerInvariant();

environment["CQYH_SWVEN_CONFIG_PAK_BYTES"]=pakIdentity.Length.ToString(System.Globalization.CultureInfo.InvariantCulture);

environment["CQYH_SWVEN_TRACE_DIR"]=output;

environment["CQYH_SWVEN_CLIENT_ROOT"]=root;

environment["CQYH_SWVEN_WINDOW_TITLE"]=launchProfile.WindowTitle;

if(args[0] is "--fixture-ui" or "--fixture-ui-zero-prefix")environment["CQYH_SWVEN_EMPTY_UI_ADAPTER"]="1";

if(userSession||args[0] is "--fixture-canonical" or "--fixture-scene")environment["CQYH_SWVEN_CANONICAL_ROLE_ADAPTER"]="1";

if(sceneMode)environment["CQYH_SWVEN_CANONICAL_SCENE_ADAPTER"]="1";

// Public material only. The bridge's generated private key stays in this process.

environment["CQYH_SWVEN_NETWORK_PUBLIC_DER"]=Convert.ToBase64String(codec.PublicDer);

var originalNetworkPublic=System.Text.Json.JsonDocument.Parse(File.ReadAllText(Path.Combine(AppContext.BaseDirectory,"original-network-public.json")));

environment["CQYH_SWVEN_ORIGINAL_NETWORK_N"]=originalNetworkPublic.RootElement.GetProperty("n_hex").GetString()!;

// Keep the original version-specific startup signature and hook; add an offset-free read-only trace.

var displayArgs=OwnedSwvenStartup.StartupDisplay.ForLaunch(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),"My Games"),key);
if(sceneMode)displayArgs+=" -LOG="+bridge.RefineEvents.Name;
Log(displayArgs.Length==0?"沿用已有显示配置":"首次启动或显示设置不适用，本次采用 1280×720 窗口模式");
var process=NativeDllInjector.StartWithDllInjection(Path.Combine(root,profile.GameRelativePath),profile.BuildCommandLine(server,ticket.Text)+displayArgs,root,

    new[]{Path.Combine(root,profile.InjectDllRelative),Path.Combine(AppContext.BaseDirectory,"SwvenLoginTrace.dll"),Path.Combine(AppContext.BaseDirectory,"SwvenRoleDispatchTrace.dll")},environment);


File.WriteAllText(Path.Combine(output,"owned-client.pid"),process.Id.ToString());

bridge.ClientPid=process.Id;

if(userSession) _ = Task.Run(() => GuiTransitionMonitor.WatchGame(process,sessionName:sceneMode ? bridge.RefineEvents.Name : null));
var windowMonitor = Task.Run(() => GuiTransitionMonitor.RunAsync(process,output));

_ = Task.Run(() => GameWindowTitle.RunAsync(process,launchProfile.WindowTitle,Log));

Log("游戏进程已启动 PID="+process.Id+"。");

if(Environment.GetEnvironmentVariable("CQYH_SWVEN_CAPTURE_CODE")=="1")

 _ = Task.Run(async()=>{await Task.Delay(15000);try{await OwnedCodeDump.Run(output);Log("Read-only code sections and network callback addresses captured.");}catch(Exception e){Log("Code snapshot unavailable: "+e.Message);}});

else Log("Bulk code snapshot disabled for this functional/performance run; bounded state requests remain available.");

while(!process.HasExited){

  await Task.Delay(5000);
  if(process.HasExited)break;
  await SendAccount(new byte[]{0x10,0x05},CancellationToken.None);

  // The already-authorized diagnostic launcher reads its OWN child only.

  // A fixed local request enables bounded observations, never arbitrary commands.

  var observe=Path.Combine(output,"observe-owned.request");

  if(File.Exists(observe)){

   File.Delete(observe);

   try{await OwnedCodeDump.ProtocolState(output);OwnedReflection.Run(output);await OwnedCodeDump.RoleBoundary(output);Log("Own-child bounded protocol/role/code observation completed; no process writes.");}

   catch(Exception ex){Log("Own-child observation unavailable: "+ex.GetType().Name+": "+ex.Message);}

  }

 }

 if (process.HasExited)
 {
    await Task.WhenAny(windowMonitor,Task.Delay(1200));
    Log($"游戏进程已退出 PID={process.Id}，退出码 0x{unchecked((uint)process.ExitCode):X8}。");
 }
} finally {

 startupLease.Dispose();

 Log("启动会话已结束，临时登录配置已释放。");

}



} catch(Exception startupError) { Console.Error.WriteLine("启动失败："+startupError.Message);Environment.ExitCode=1; }


using Wushuang.Launcher.Core;

using System.Buffers.Binary;

using System.Net;

using System.Net.Sockets;

using System.Runtime.InteropServices;

using System.Text;

using SwvenClientSync.Candidate;



// Local diagnostic bridge, scoped to ONE client PID and that launcher's real ticket.

// Never serves remote clients, never picks a ticket by time/IP, never replays a role list.

sealed class OwnedLoginBridge : IDisposable {

 readonly RiftPanel riftPanel=new();
 readonly ConnectionHistory history=new();
 readonly RefineSession refinement=new();
 internal readonly RefineEvents RefineEvents=new();
 readonly SemaphoreSlim refineOrder=new(1,1);
 internal readonly NativeStrength strengthen=new();
 readonly RankRecovery ranks=new();
 readonly ClassicHooks classicHooks=new();
 readonly ComposeRequest compose=new();
 readonly RoleHead roleHead;
 readonly ServerEndpoint backendEndpoint;

 readonly TcpListener listener=new(IPAddress.Loopback,8701);

 readonly Func<Task<string>> acquireTicket;readonly Action<string> log;readonly CancellationTokenSource lifetime=new();

 readonly RsaFrameCodec codec;

 readonly bool diagnosticBit15;

 readonly bool zeroPrefixExperiment;

 readonly string? privateAudit;

 readonly bool canonicalRoles;

 readonly bool canonicalScene;uint selectedRole;ulong selectionEpoch;readonly Dictionary<uint,byte> roleClasses=new();

 readonly HashSet<ushort> savedUpstream=new();

 volatile bool backendSupportsSixMountSlots;

 volatile bool mountProfileAdvertised;

 readonly int[] backendSizes=new int[1023];bool backendProfile,sceneSelected;readonly HashSet<ushort> savedScene=new();int savedSceneBytes;

 int savedReturnWatch;readonly HashSet<ushort> closedSceneFrames=new();

 readonly Action? startupConnected;

 public int ClientPid {get;set;}
 CutTracker? cut;
 public void RouteCutNumbers(string output){
    cut=new CutTracker(output,log,lifetime.Token);
    classicHooks.CutReceived+=cut.Hit;
 }

 public OwnedLoginBridge(Func<Task<string>> acquireTicket,Action<string> log,RsaFrameCodec codec,bool diagnosticBit15=false,bool zeroPrefixExperiment=false,string? privateAudit=null,bool canonicalRoles=false,bool canonicalScene=false,ServerEndpoint? backendEndpoint=null,Action? startupConnected=null){this.startupConnected=startupConnected;this.backendEndpoint=backendEndpoint??new ServerEndpoint("10.0.144.46",18701);roleHead=new RoleHead(this.backendEndpoint.Host+"-"+this.backendEndpoint.Port);this.acquireTicket=acquireTicket;this.log=log;this.codec=codec;this.diagnosticBit15=diagnosticBit15;this.zeroPrefixExperiment=zeroPrefixExperiment;this.privateAudit=privateAudit;this.canonicalRoles=canonicalRoles;this.canonicalScene=canonicalScene;listener.Start(1);}

 public async Task Run(){

  try{

   using var client=await listener.AcceptTcpClientAsync(lifetime.Token);client.NoDelay=true;listener.Stop();

   for(int i=0;ClientPid==0&&i<100;i++)await Task.Delay(10,lifetime.Token);

   if(ClientPid==0||Owner(((IPEndPoint)client.Client.RemoteEndPoint!).Port)!=ClientPid)throw new InvalidDataException("Connection is not the owned diagnostic client");

   startupConnected?.Invoke();

   log("Owned bridge accepted verified PID="+ClientPid+" on loopback8701; backend="+backendEndpoint+".");

   var input=client.GetStream();using var timeout=CancellationTokenSource.CreateLinkedTokenSource(lifetime.Token);timeout.CancelAfter(45000);

   bool loggedIn=false;

   {

    byte[] head=new byte[4];await input.ReadExactlyAsync(head,timeout.Token);

    ushort op=BinaryPrimitives.ReadUInt16LittleEndian(head),declared=BinaryPrimitives.ReadUInt16LittleEndian(head.AsSpan(2));

    log($"Native initial header op={op} declared={declared}; payload redacted.");

    if(op==1001&&declared==260){

     byte[] body=new byte[256];await input.ReadExactlyAsync(body,timeout.Token);loggedIn=true;

     var initial=new byte[260];head.CopyTo(initial,0);body.CopyTo(initial,4);

     try{var clear=codec.DecryptClientFrame(initial);log("Own-key initial-envelope decrypt succeeded; clear-bytes="+clear.Length+"; content never logged and not substituted for backend authentication.");System.Security.Cryptography.CryptographicOperations.ZeroMemory(clear);}

     catch(System.Security.Cryptography.CryptographicException){log("Initial envelope does not use the bridge RSA encryption key; stays opaque; only real own-session ticket authenticates backend.");}

     System.Security.Cryptography.CryptographicOperations.ZeroMemory(body);System.Security.Cryptography.CryptographicOperations.ZeroMemory(initial);

    }

    // Do not treat arbitrary unknown bytes as a96B prelude, as the reference code does.

    else throw new InvalidDataException("Unsupported initial framing; saved header only, no guessed login.");

   }

   if(!loggedIn)return;

   using var backend=new TcpClient(){NoDelay=true};await backend.ConnectAsync(backendEndpoint.Host,backendEndpoint.Port,lifetime.Token);

   var auth=new byte[164];BinaryPrimitives.WriteUInt16LittleEndian(auth,1001);

   var ticket=await acquireTicket();

   if(ticket.Length!=32||ticket.Any(c=>!Uri.IsHexDigit(c)))throw new InvalidDataException("Real ticket required");

   Encoding.ASCII.GetBytes(ticket).CopyTo(auth,72);Encoding.ASCII.GetBytes("02:00:00:00:00:01").CopyTo(auth,136);

   await backend.GetStream().WriteAsync(auth,lifetime.Token);Array.Clear(auth);

   log("Forwarded per-launch ticket through existing backend authentication; no placeholder or global ticket fallback.");

   if(canonicalScene){riftPanel.Connect(backend.GetStream());}
   if(canonicalScene)_=RefineEvents.Run(()=>refinement.Current(selectedRole),async chosen=>{
       await refineOrder.WaitAsync(lifetime.Token);
       try{
           var cmd=refinement.Accept(selectedRole,chosen);
           if(cmd==null)return false;
           await riftPanel.Write(backend.GetStream(),cmd,lifetime.Token);
           return true;
       }finally{refineOrder.Release();}
   },lifetime.Token);
   var rankPump=canonicalScene?ranks.Run((bytes,ct)=>riftPanel.Write(backend.GetStream(),bytes,ct),
       ()=>GuiTransitionMonitor.RankPaused,lifetime.Token):Task.CompletedTask;
   if(canonicalScene)_=rankPump.ContinueWith(t=>{
       log("Rank writer stopped: "+t.Exception!.GetBaseException().GetType().Name);
       lifetime.Cancel();
   },TaskContinuationOptions.OnlyOnFaulted);
   var down=LoginDownstream(backend.GetStream(),input);var up=canonicalScene?SceneUpstream(input,backend.GetStream()):Pump(input,backend.GetStream(),"client->C++");

   var ended=await Task.WhenAny(down,up);
   if(canonicalScene && ClientPid>0 && selectionEpoch!=0)
       history.Save(ClientPid,ended==down?"server-to-game":"game-to-server",ended.Exception?.GetBaseException() ?? (ended.IsCanceled ? new OperationCanceledException() : null));
   if(ended.IsFaulted)log("Bridge stream ended first: "+(ended==down?"backend->client":"client->backend")+" / "+ended.Exception!.GetBaseException().GetType().Name);else log("Bridge stream completed first: "+(ended==down?"backend->client":"client->backend"));lifetime.Cancel();

   try{await Task.WhenAll(down,up);}catch(OperationCanceledException){}

  }catch(Exception ex){log("Owned bridge stopped: "+ex.GetType().Name+": "+ex.Message);}

 }

 async Task LoginDownstream(NetworkStream source,NetworkStream destination){

  var guildScene=new SwvenGuildSceneState();

  while(true){

   history.DownStage="read-header";
   byte[] header=new byte[2];await source.ReadExactlyAsync(header,lifetime.Token);

   var opcode=BinaryPrimitives.ReadUInt16LittleEndian(header);int length;
   history.Down=opcode;history.DownStage="read-body";

   if(opcode==1002){Array.Resize(ref header,4);await source.ReadExactlyAsync(header.AsMemory(2),lifetime.Token);length=BinaryPrimitives.ReadUInt16LittleEndian(header.AsSpan(2));}

   else {

    length=SwvenBridgeFrames.BackendLength(opcode,backendProfile,backendSizes);

    if(length==-1){Array.Resize(ref header,4);await source.ReadExactlyAsync(header.AsMemory(2),lifetime.Token);length=BinaryPrimitives.ReadUInt16LittleEndian(header.AsSpan(2));}

    if(length<2)throw new InvalidDataException("Unmapped backend frame "+opcode);

   }

   if(length<header.Length||length>65535)throw new InvalidDataException("Backend frame length");

   var frame=new byte[length];header.CopyTo(frame,0);await source.ReadExactlyAsync(frame.AsMemory(header.Length),lifetime.Token);

   if(opcode is 9 or 1001 or 1003 or 1004 or 1009 or 12 or 39 or 41)compose.Reset();
   if(opcode is 9 or 1001 or 1003 or 1009 or 40 or 41)cut?.Leave();
   history.DownStage="dispatch";
   // Error packets bypass scene conversion. The low 16 bits at offset 2
   // are in the clear. Never persist the two parameters.
   if(canonicalScene && sceneSelected && opcode==9)history.Observe(opcode,frame);
   GuiTransitionMonitor.FromServer(opcode,length);
   if(opcode is 9 or 39 or 40 or 41 or 62 or 63 or 78 or 116 or 117 or 118 or 119 or 120 or 516 or 517 or 518 or 519 or 521 or 522 or 523 or 526 or 1003 or 1009)
       history.Mark("in",opcode,length);
   if(savedReturnWatch>0){savedReturnWatch--;log($"Saved-return backend frame opcode={opcode} bytes={frame.Length} selected={sceneSelected}; payload not recorded.");}

   if(opcode==1002){

    if(frame.Length<91)throw new InvalidDataException("Backend login profile missing");

    using(var legacy=new System.IO.Compression.ZLibStream(new MemoryStream(frame,90,frame.Length-90,false),System.IO.Compression.CompressionMode.Decompress)){

     byte[] lengths=new byte[4092];await legacy.ReadExactlyAsync(lengths,lifetime.Token);if(legacy.ReadByte()!=-1)throw new InvalidDataException("Backend profile boundary");

     for(int i=0;i<backendSizes.Length;i++)backendSizes[i]=BinaryPrimitives.ReadInt32LittleEndian(lengths.AsSpan(i*4,4));backendProfile=true;

     backendSupportsSixMountSlots=backendSizes[SwvenMountProjection.ProfileRequest]==2;

    }

    var table=File.ReadAllBytes(Path.Combine(AppContext.BaseDirectory,"swven-server-table.zlib"));

    byte[] profile;

    using(var z=new System.IO.Compression.ZLibStream(new MemoryStream(table),System.IO.Compression.CompressionMode.Decompress)){

     var decoded=new byte[4093];int count=0,n;while((n=await z.ReadAsync(decoded.AsMemory(count),lifetime.Token))>0){count+=n;if(count==decoded.Length)throw new InvalidDataException("Oversized profile");}if(count!=4092)throw new InvalidDataException("Invalid negotiated profile");profile=decoded[..4092];

    }

    if(BinaryPrimitives.ReadInt32LittleEndian(profile.AsSpan(1004*4))!=-1)throw new InvalidDataException("Role-list profile must remain variable length");

    var translated=new byte[90+table.Length];Array.Copy(frame,translated,90);table.CopyTo(translated,90);BinaryPrimitives.WriteUInt16LittleEndian(translated.AsSpan(2),(ushort)translated.Length);

    var options=BinaryPrimitives.ReadUInt32LittleEndian(translated.AsSpan(71));

    if(diagnosticBit15)BinaryPrimitives.WriteUInt32LittleEndian(translated.AsSpan(71),options|0x8000u);

    log($"Login capability flags original=0x{options:x8} diagnostic-bit15={diagnosticBit15}; promotion masks retained; no production profile changed.");

    await destination.WriteAsync(translated,lifetime.Token);log("C++ real login ack plus verified swven size table sent: "+translated.Length);

   }else if(opcode==1012){await destination.WriteAsync(new byte[]{0xf4,3,frame[2],0},lifetime.Token);log("Translated1012 state3B->4B.");}

   else if(opcode is 1004 or 1005){

    // All observed nonempty lists/create ACKs have two varying nonzero prefix

    // DWORDs. Their semantics are not recovered: zero is NOT a proven default.

    // Keep only the explicitly labelled empty-list experiment until resolved.

    if(!canonicalRoles&&!zeroPrefixExperiment&&(opcode==1005||frame[2]!=0))throw new InvalidDataException("Role prefix semantics unresolved; nonempty/create output disabled, no invented prefix");

    // The current Gate XORs bytes >=4, even for its fixed legacy frames.

    // Decode exactly once here; the new client removes its own wire XOR later.

    var decoded=(byte[])frame.Clone();for(int i=4;i<decoded.Length;i++)decoded[i]^=129;

    // Own test character data only; never login packets, tickets or passwords.

    if(privateAudit is not null)await File.WriteAllBytesAsync(Path.Combine(privateAudit,$"own-role-source-{opcode}.private.bin"),decoded,lifetime.Token);

    if(opcode==1005)log($"Own backend create fields: career={decoded[63]} sex={decoded[64]} level={decoded[69]}; identity/name remain private.");

    if(canonicalRoles){

     roleHead.Project(decoded,DateTimeOffset.UtcNow.ToUnixTimeSeconds());
     var ownedPayload=CanonicalRoleEnvelope.Encode(decoded);ushort channel=canonicalScene?(ushort)12:opcode;var ownedFrame=codec.SignFrame(channel,ownedPayload);

     if(opcode==1004){roleClasses.Clear();for(int i=0;i<decoded[2];i++)roleClasses[BinaryPrimitives.ReadUInt32LittleEndian(decoded.AsSpan(3+i*94))]=decoded[64+i*94];}else roleClasses[BinaryPrimitives.ReadUInt32LittleEndian(decoded.AsSpan(2))]=decoded[63];

     await destination.WriteAsync(ownedFrame,lifetime.Token);

     log($"Sent OWNROLE1 authenticated canonical backend role packet opcode={opcode} bytes={decoded.Length} channel={channel}; actual backend data only.");

     continue;

    }

    byte[] payload;string error;

    bool valid=opcode==1004

     ?BoundedRoleCodec.TryEncodeList(decoded,out payload,out error,zeroPrefixExperiment)

     :BoundedRoleCodec.TryEncodeCreateAck(decoded,out payload,out error,zeroPrefixExperiment);

    if(!valid)throw new InvalidDataException("Own new-role diagnostic codec rejected: "+error);

    if(zeroPrefixExperiment)log("EXPERIMENT ONLY: zero role prefix is an unproven hypothesis; actual backend role fields retained; acceptance must be observed, not assumed.");

    var translated=codec.SignFrame(opcode,payload);

    static ulong Fingerprint(byte[] data){ulong h=14695981039346656037UL;foreach(byte b in data){h^=b;h=unchecked(h*1099511628211UL);}return h;}

    var unmasked=(byte[])translated.Clone();for(int i=4;i<unmasked.Length;i++)unmasked[i]^=129;

    log($"Own role frame opcode={opcode} fingerprints wire={Fingerprint(translated):x16} after-XOR={Fingerprint(unmasked):x16}; ciphertext only, no credentials.");

    await destination.WriteAsync(translated,lifetime.Token);

    log($"Sent actual own C++ role data as RSA1024 type1/XOR129: clear={payload.Length} wire={translated.Length}; bounded new-character scope only, native UI not yet verified.");

   }else if(opcode==1009){

    if(frame.Length!=2)throw new InvalidDataException("Actual return-to-selection boundary");

    strengthen.Reset();riftPanel.Close();savedReturnWatch=96;closedSceneFrames.Clear();sceneSelected=false;selectedRole=0;savedScene.Clear();savedSceneBytes=0;

    guildScene.Select(0);
    ranks.Reset();

    if(canonicalScene){var clear=(byte[])frame.Clone();await destination.WriteAsync(codec.SignFrame(12,CanonicalRoleEnvelope.Encode(clear)),lifetime.Token);}else await destination.WriteAsync(frame,lifetime.Token);

    log("Real backend logout/save completed; forwarded native return-to-selection and cleared scene-scoped protocol state.");

   }else if(opcode is 1006 or 1007 or 1008){

    if(frame.Length!=6)throw new InvalidDataException("Role lifecycle reply must contain the real complete role ID");

    if(canonicalScene){var clear=(byte[])frame.Clone();for(int i=4;i<clear.Length;i++)clear[i]^=129;await destination.WriteAsync(codec.SignFrame(12,CanonicalRoleEnvelope.Encode(clear)),lifetime.Token);}else await destination.WriteAsync(frame,lifetime.Token);

    log($"真实角色操作回执 opcode={opcode} 已转发，角色列表由客户端原生流程更新。");

   }else if(opcode==1003){

    var accepted=(byte[])frame.Clone();for(int i=4;i<accepted.Length;i++)accepted[i]^=129;

    selectedRole=BinaryPrimitives.ReadUInt32LittleEndian(accepted.AsSpan(2));

    if(selectedRole==0||selectedRole>=0x10000000)throw new InvalidDataException("Invalid real selected role");

    classicHooks.Reset();
    guildScene.Select(selectedRole);
    strengthen.Select(roleClasses.TryGetValue(selectedRole,out var profession)?(int)profession:-1);
    ranks.Reset();

    selectionEpoch++;sceneSelected=true;await destination.WriteAsync(frame,lifetime.Token);log("Real backend selection accepted (1003); selected identity bound to this connection and epoch.");

   }else if(canonicalRoles&&sceneSelected&&opcode!=9){

    // Do not send old gameplay layouts under the NEW negotiated table. Retain

    // one bounded packet per opcode from this own fixture for the scene adapter.

    var decoded=(byte[])frame.Clone();for(int i=4;i<decoded.Length;i++)decoded[i]^=129;

    if(canonicalScene)history.Observe(opcode,decoded);
    if(canonicalScene && opcode is 15 or 17 or 128 or 129 or 130 or 137) {
     if(!classicHooks.Accept((ushort)opcode,decoded)){
      GuiTransitionMonitor.RankEvent("item.rejected."+opcode);
      log($"Inventory frame rejected before dispatch: opcode={opcode} bytes={decoded.Length}.");
      continue;
     }
    }
    if(canonicalScene&&opcode==167)riftPanel.Inspect(decoded,lifetime.Token,log);
    if(opcode==41){riftPanel.Close();ranks.Reset();}
    if(canonicalScene && (opcode==905 || opcode==662)){
     if(!ranks.Allow(decoded,GuiTransitionMonitor.RankPaused))continue;
     if(opcode==662){
      int occupied=0;
      for(int i=0;i<10;i++)if(BinaryPrimitives.ReadUInt64LittleEndian(decoded.AsSpan(11+i*8))!=0)occupied++;
      GuiTransitionMonitor.RankReady(decoded[2],occupied,(int)BinaryPrimitives.ReadUInt32LittleEndian(decoded.AsSpan(7)));
     }
    }
    if(canonicalScene&&opcode==663){
     var updates=guildScene.Occupy(decoded);
     await WriteGuildSceneFrames(destination,updates);
     if(updates.Length!=0)log($"Sabac owner forwarded, queued identities={updates.Length-1}.");
    }else if(canonicalScene&&opcode==588){

     try{

      var snapshot=guildScene.Roster(decoded);

      await WriteGuildSceneFrames(destination,snapshot);

      if(savedScene.Add((ushort)(opcode|0x8000)))log($"Guild snapshot validated: {decoded[34]} authoritative members; owner state {(snapshot.Length==0?"queued until arrival":"applied")}.");

     }catch(Exception ex) when(ex is InvalidDataException or DecoderFallbackException){

      if(savedScene.Add((ushort)(opcode|0x4000)))log("Invalid guild snapshot skipped: "+ex.Message);

     }

    }else if(canonicalScene&&opcode==223){

     await WriteGuildSceneFrames(destination,guildScene.Actor(decoded));

     if(savedScene.Add((ushort)(opcode|0x8000)))log("Guild actor membership mapped 223->226, including zero for removal.");

    }else if(canonicalScene&&(opcode==12||opcode==14||opcode==15||opcode==39||opcode==41)){

     if(opcode==41)guildScene.LeaveScene();

     var body=CanonicalSceneEnvelope.Encode(decoded,selectedRole,selectionEpoch);
     if(opcode==39)cut?.Enter(ClientPid);
     if(opcode==15)GuiTransitionMonitor.InventoryFrame(15,decoded);
     if(opcode==39){
         await WriteGuildSceneFrames(destination,guildScene.BeforeEnter());
     }

     await destination.WriteAsync(codec.SignFrame(12,body),lifetime.Token);

     if(opcode==39){
         await WriteGuildSceneFrames(destination,guildScene.Arrive());
         if(strengthen.Enter())await riftPanel.Write(source,NativeStrength.Query,lifetime.Token);
     }

     log($"Signed authoritative scene snapshot opcode={opcode}; native loading and item ownership retained.");

    }else if(canonicalScene&&CanonicalConsignEnvelope.TryEncode(decoded,selectedRole,selectionEpoch,out var consignEnvelope)){

     await destination.WriteAsync(codec.SignFrame(12,consignEnvelope),lifetime.Token);

     log($"Authoritative own-selling list signed: kind=2 count={decoded[5]} selectionEpoch={selectionEpoch}; no synthetic rows.");

    }else if(canonicalScene&&CanonicalPrivilegeExpiryEnvelope.TryEncode(decoded,selectedRole,selectionEpoch,out var privilegeExpiryEnvelope)){

     await destination.WriteAsync(codec.SignFrame(12,privilegeExpiryEnvelope),lifetime.Token);

    }else if(canonicalScene&&CanonicalEliteEnvelope.TryEncode(decoded,selectedRole,selectionEpoch,out var eliteEnvelope)){

     await destination.WriteAsync(codec.SignFrame(12,eliteEnvelope),lifetime.Token);

     ushort eliteTarget=BinaryPrimitives.ReadUInt16LittleEndian(decoded.AsSpan(4));

     if(eliteTarget==389&&SwvenAppearanceCodec.TryDown(decoded,out var luckPreference))

      await destination.WriteAsync(SwvenBridgeFrames.EncodeAppearance(luckPreference!,codec),lifetime.Token);

     if(savedScene.Add((ushort)(eliteTarget|0x8000)))log($"Authoritative elite/luck state target={eliteTarget} signed to selected role={selectedRole}, epoch={selectionEpoch}.");

    }else if(canonicalScene&&CanonicalWingEnvelope.TryEncode(decoded,selectedRole,selectionEpoch,out var wingEnvelope)){

     roleHead.ObserveWing(selectedRole,wingEnvelope.AsSpan(24));
     await destination.WriteAsync(codec.SignFrame(12,wingEnvelope),lifetime.Token);

     log($"Authoritative full wing state signed: enabled={BinaryPrimitives.ReadUInt32LittleEndian(decoded.AsSpan(6))} level={BinaryPrimitives.ReadUInt32LittleEndian(decoded.AsSpan(14))} ownedCount={BinaryPrimitives.ReadUInt32LittleEndian(decoded.AsSpan(30))} selectionEpoch={selectionEpoch}; native393 remains unchanged.");

   }else if(canonicalScene&&SwvenAppearanceCodec.TryDown(decoded,out var appearance)){

     // Signed wings392/393 and ordinary couture419/420 have different envelopes.

     if(appearance!.Opcode==419)roleHead.Observe(selectedRole,appearance.Payload,DateTimeOffset.UtcNow.ToUnixTimeSeconds());
     if(appearance.Opcode is 434 or 435 && !strengthen.Accept(appearance.Opcode,appearance.Payload))continue;
     var wire=SwvenBridgeFrames.EncodeAppearance(appearance!,codec);

     await destination.WriteAsync(wire,lifetime.Token);

     if(savedScene.Add((ushort)(opcode|0x8000)))log($"Appearance downstream carrier907 target={appearance!.Opcode} signed={appearance.Sign}; authoritative backend state only.");

    }else if(canonicalScene&&opcode==150){

     if(CanonicalDropEnvelope.TryEncode(decoded,selectedRole,selectionEpoch,out var dropEnvelope)){

      await destination.WriteAsync(codec.SignFrame(12,dropEnvelope),lifetime.Token);

      if(savedScene.Add((ushort)(opcode|0x8000)))log("Authoritative new drop150 sent through own signed12 envelope; native post-decode body, no simulated drop.");

     }else log("Rejected malformed own drop150 boundary; later downstream frames remain active.");

    }else if(canonicalScene&&SwvenGameplayCodec.TryDown(decoded,out var mapped,out var meaning,opcode==360&&BinaryPrimitives.ReadUInt32LittleEndian(decoded.AsSpan(2))==selectedRole&&roleClasses.TryGetValue(selectedRole,out var realClass)?realClass:null,mountProfileAdvertised,strengthen.Item)){

     if(mapped.Length<2||BinaryPrimitives.ReadUInt16LittleEndian(mapped)>=1023)throw new InvalidDataException("Mapped downstream opcode");

     int target=BinaryPrimitives.ReadUInt16LittleEndian(mapped);int declared=SwvenGameplayProfile.Sizes[target];

     if(declared==0||(declared>0&&declared!=mapped.Length)||(declared==-1&&(mapped.Length<4||BinaryPrimitives.ReadUInt16LittleEndian(mapped.AsSpan(2))!=mapped.Length)))

      throw new InvalidDataException($"Mapped downstream profile mismatch old={opcode} new={target} bytes={mapped.Length}");

     if(opcode==261)compose.Result(decoded,(bytes,ct)=>riftPanel.Write(source,bytes,ct),lifetime.Token,log);
     if(classicHooks.ObserveMapped(opcode,mapped,log))continue;
     // Observe resolved hits only. Always forward the original mapped result, including lethal hits.
     if(opcode==97 && cut!=null && CriticalStrike.TryRead(mapped,selectedRole,out uint victim,out int damage) && ClassicHooks.Enabled)
        cut.Hit(new(victim,damage,true));
     if(opcode==583){
        await WriteGuildSceneFrames(destination,guildScene.Identity(mapped));
        continue;
     }
     byte[] canonicalItem=mapped;
     mapped=refinement.Display(selectedRole,opcode,mapped,out var previewResult);if(mapped.Length==0)continue;
     if(previewResult!=null)RefineEvents.Arm(refinement.Current(selectedRole));
     if(opcode is 129 or 130)strengthen.Move(opcode,mapped);
     if(opcode is 128 or 129 or 130 or 137)GuiTransitionMonitor.InventoryFrame(opcode,mapped);
     if(opcode==370)log($"Auto-battle backend accepted: enabled={BinaryPrimitives.ReadUInt32LittleEndian(decoded.AsSpan(2))}; translated native373 result=0, not enabled flag.");

     if(opcode==145&&decoded.Length==7&&mapped.Length==7)log($"Mount riding projection stored={decoded[6]} client={mapped[6]}.");

     if(opcode==317&&decoded.Length==3&&mapped.Length==3)log($"Mount selection result stored={decoded[2]} client={mapped[2]}.");

     var outgoing=RefineSession.ClientUpdate(mapped,canonicalItem);
     history.DownStage="write-client";
     await destination.WriteAsync(outgoing,lifetime.Token);
     history.LastMappedWrite=target;
     if(opcode is 44 or 52 or 55 or 78 or 96 or 97 or 116 or 117 or 118 or 119 or 120 or 123 or 135)
        history.Mark("written",target,outgoing.Length);
     history.DownStage="post-write";
     if(opcode is 40 or 597 or 602){

      if(opcode==40)guildScene.LeaveScene();

      else await WriteGuildSceneFrames(destination,guildScene.LeaveGuild());

     }

     // Local title changes already have an authoritative 83 -> 84 notification.
     // A self appearance refresh must never replay that notification.
     if(opcode==64 && BinaryPrimitives.ReadUInt32LittleEndian(decoded.AsSpan(2))!=selectedRole){

      // Source appearance's real title uses the already verified standalone

      // title notification; do not guess a field in new65's model extensions.

      byte[] title=new byte[7];BinaryPrimitives.WriteUInt16LittleEndian(title,84);

      decoded.AsSpan(2,4).CopyTo(title.AsSpan(2));title[6]=decoded[45];

      for(int i=4;i<title.Length;i++)title[i]^=129;

      await destination.WriteAsync(title,lifetime.Token);

     }

     if(savedScene.Add((ushort)(opcode|0x8000)))log($"Gameplay downstream {opcode}->{target} ({meaning}), bytes={mapped.Length}; values from own C++ backend.");

    }else if(canonicalScene && opcode==78 && decoded.Length==14){
     history.RejectedHp(decoded);
     continue;
    }else if(opcode==516){
     history.Mark("rejected",opcode,length);
    }else if(savedScene.Add((ushort)(opcode|0x4000))){

     log($"Explicitly unsupported backend S2C opcode={opcode} bytes={decoded.Length}; frame skipped without claiming business success.");

    }

    if(privateAudit is not null&&savedScene.Add(opcode)&&savedSceneBytes+frame.Length<=1024*1024){

     var directory=Path.Combine(privateAudit,"own-scene-source");Directory.CreateDirectory(directory);

     await File.WriteAllBytesAsync(Path.Combine(directory,$"{opcode}.private.bin"),decoded,lifetime.Token);savedSceneBytes+=frame.Length;

     log($"Own backend scene source retained: opcode={opcode} bytes={frame.Length}; scene adapter pending.");

    }

   }else if(canonicalScene&&opcode==1001){

    // Selection/create/delete refusals are gateway lifecycle responses, not
    // late packets from the world that was saved on logout. Preserve the
    // actual backend error and let the native selection UI show its reason.
    // Never synthesize a delete ACK, bypass guild/orders checks, or infer a
    // successful deletion from a request.
    if(frame.Length!=14)throw new InvalidDataException("Gateway lifecycle error boundary");
    var clear=(byte[])frame.Clone();for(int i=4;i<clear.Length;i++)clear[i]^=129;
    if(!SwvenGameplayCodec.TryDown(clear,out var refusal,out var reason)||refusal.Length!=14||BinaryPrimitives.ReadUInt16LittleEndian(refusal)!=1001)
     throw new InvalidDataException("Gateway lifecycle error conversion");
    int error=BinaryPrimitives.ReadInt32LittleEndian(clear.AsSpan(2));
    int parameter1=BinaryPrimitives.ReadInt32LittleEndian(clear.AsSpan(6));
    int parameter2=BinaryPrimitives.ReadInt32LittleEndian(clear.AsSpan(10));
    for(int i=4;i<refusal.Length;i++)refusal[i]^=129;
    await destination.WriteAsync(refusal,lifetime.Token);
    log($"Gateway lifecycle refusal delivered in selection: code={error} parameter1={parameter1} parameter2={parameter2}; real backend checks retained.");

   }else if(canonicalScene&&opcode!=9){

    // Return1009 may precede the old world's final aura/despawn/leave packets.

    // Their opcode/length contracts differ from the new client's table. Never

    // send legacy scene bytes into selection UI or the next scene's stream.

    // Real role replies above remain active; scene conversion resumes only

    // after the backend accepts the next selection1003.

    if(closedSceneFrames.Add(opcode))log($"Closed-scene legacy frame suppressed opcode={opcode} bytes={frame.Length}; no raw forwarding into new-client selection stream.");

   }else{

    if(canonicalScene&&frame.Length!=SwvenGameplayProfile.Sizes[9])throw new InvalidDataException("Connection frame boundary outside scene");

    await destination.WriteAsync(frame,lifetime.Token);

   }

  }

 }

 async Task WriteGuildSceneFrames(NetworkStream destination,byte[][] frames){

  foreach(var clear in frames){

   int target=BinaryPrimitives.ReadUInt16LittleEndian(clear);

   int expected=SwvenGameplayProfile.Sizes[target];

   if(target is not (226 or 583 or 588 or 663)||(expected!=-1&&expected!=clear.Length)||

      (expected==-1&&BinaryPrimitives.ReadUInt16LittleEndian(clear.AsSpan(2))!=clear.Length))

    throw new InvalidDataException("Guild scene profile boundary");

   for(int i=4;i<clear.Length;i++)clear[i]^=129;

   await destination.WriteAsync(clear,lifetime.Token);

  }

 }

 // New-client packet boundaries are independently verified. In particular214

 // is2B here while old Gate expects6B; raw TCP forwarding would desynchronize it.

 async Task SceneUpstream(NetworkStream source,NetworkStream destination){

  while(true){

   history.UpStage="read-header";
   byte[] head=new byte[2];await source.ReadExactlyAsync(head,lifetime.Token);

   ushort op=BinaryPrimitives.ReadUInt16LittleEndian(head);

   history.Up=op;history.UpStage="read-body";
   int length=SwvenGameplayCodec.ClientLength(op);

   if(length==0)length=op switch {

    1002=>40,1003=>6,1004=>6,1005=>6,1006=>6,1007=>6,23=>6,12=>10,17=>6,18=>6,19=>10,

    580=>2,214=>2,21=>6,65=>6,67=>2,297=>6,515=>10,552=>10,

    525=>40,274=>2,254=>3,40=>4,333=>2,651=>2,646=>2,653=>2,189=>9,267=>26,352=>2,269=>386,268=>20,353=>66,

    _=>0

   };

   if(length==-1||op==138){

    Array.Resize(ref head,4);await source.ReadExactlyAsync(head.AsMemory(2),lifetime.Token);

    length=BinaryPrimitives.ReadUInt16LittleEndian(head.AsSpan(2));

    if(length<4||length>65535||(op==138&&(length-4)%5!=0))throw new InvalidDataException("Variable upstream packet boundary");

   }

   if(length==0){

    // Fail closed for UPSTREAM BUSINESS, not for the whole connection: allow

    // already-earned real loading/HP/MP replies to finish. Never guess where

    // another frame starts after an unknown request, or scan for an opcode.

    history.UpStage="unknown-boundary";history.Mark("unknown",op,0);
    log("Unverified new C2S boundary "+op+"; upstream quarantined without resync; real downstream remains active.");

    byte[] pending=new byte[8192];

    while(await source.ReadAsync(pending,lifetime.Token)>0){}

    return;

   }

   byte[] frame=new byte[length];head.CopyTo(frame,0);await source.ReadExactlyAsync(frame.AsMemory(head.Length),lifetime.Token);

   history.UpStage="dispatch";
   if(op is 10 or 17 or 18 or 19 or 22 or 34 or 45 or 48 or 516 or 517 or 519 or 520 or 521 or 642 or 1006)
       history.Mark("out",op,length);
   if(op is 118 or 120 or 1006)riftPanel.Close();
   
   if(op is 10 or 1006){compose.Reset();strengthen.Reset();ranks.Reset();}
   if(op==605){
    try {
     if(SwvenGameplayCodec.TryUpWire(frame,out var query,out _))ranks.Request(query);
    }catch(InvalidDataException){GuiTransitionMonitor.RankEvent("rank.invalid-request");}
    continue;
   }
   if(op is 371 or 373){
       bool ok=strengthen.Command(frame);
       log($"Strengthen click action={(op==371?"toggle":"upgrade")} accepted={ok}");
       if(!ok)continue;
   }
   bool readBooks=op==45 && strengthen.Book(frame);
   if(SwvenGameplayCodec.TryUpWire(frame,out var legacy,out var meaning)){

    if(op is 343 or 304 or 10 or 1006 or 118 or 120 or 44 or 22){
        await refineOrder.WaitAsync(lifetime.Token);
        try{
            if(!refinement.Request(selectedRole,op,op==343?frame[2]:(byte)0))continue;
            if(op==343)await riftPanel.Write(destination,legacy,lifetime.Token);
        }finally{refineOrder.Release();}
        if(op==343)continue;
    }
    if(op==220&&frame.Length==3&&legacy.Length==3)log($"Mount selection request client={frame[2]} stored={legacy[2]}.");

    if(op==267){var plain=(byte[])frame.Clone();for(int i=4;i<plain.Length;i++)plain[i]^=129;log($"Auto-battle configuration forwarded: enabled={(plain[2]&1)!=0} range={plain[7]&63} primary={BinaryPrimitives.ReadUInt32LittleEndian(plain.AsSpan(14))} secondary={BinaryPrimitives.ReadUInt32LittleEndian(plain.AsSpan(18))}; server entitlement still required.");}

    if(op==271){var plain=(byte[])frame.Clone();for(int i=4;i<plain.Length;i++)plain[i]^=129;log($"Auto-battle pause/resume request forwarded: resume={BinaryPrimitives.ReadUInt32LittleEndian(plain.AsSpan(2))}; actual backend remains authoritative.");}

    if(op==1006&&backendSupportsSixMountSlots&&!mountProfileAdvertised){

     // Authentication is already complete. This remains on the single

     // upstream writer and reaches Gate before the normal role selection.

     byte[] profile=new byte[2];

     BinaryPrimitives.WriteUInt16LittleEndian(profile,SwvenMountProjection.ProfileRequest);

     mountProfileAdvertised=true;

     await riftPanel.Write(destination,profile,lifetime.Token);

    }

    if(op==88&&!compose.Begin(frame,legacy,log)){log("Compose ignored while one request is pending.");continue;}
    history.UpStage="write-server";
    await riftPanel.Write(destination,legacy,lifetime.Token);
    history.LastUpWrite=op;
    if(readBooks)await riftPanel.Write(destination,NativeStrength.Query,lifetime.Token);

    if(op==22){var portal=(byte[])frame.Clone();for(int i=4;i<portal.Length;i++)portal[i]^=129;log($"Portal22 forwarded: client-link={BinaryPrimitives.ReadUInt32LittleEndian(portal.AsSpan(2))}; authoritative map/distance/level checks retained.");}

    if(op is not (1007 or 23 or 17 or 18 or 19 or 14))log($"Gameplay upstream {op}->{BinaryPrimitives.ReadUInt16LittleEndian(legacy)} {length}->{legacy.Length} bytes ({meaning}).");

   }else if(op==520)history.Mark("rejected",op,length);
   else if(SwvenChatCodec.IsUp(op))log($"Chat request not forwarded: {meaning}; message text not recorded.");

   else if(savedUpstream.Add(op))log($"Explicitly unsupported new C2S opcode={op} bytes={length}; isolated frame skipped, following core messages remain active.");

  }

 }

 async Task Pump(NetworkStream source,NetworkStream destination,string direction){byte[] bytes=new byte[65536];while(true){int n=await source.ReadAsync(bytes,lifetime.Token);if(n==0)return;log($"{direction} chunk={n} first-op={(n>=2?BinaryPrimitives.ReadUInt16LittleEndian(bytes):0)}");await destination.WriteAsync(bytes.AsMemory(0,n),lifetime.Token);}}

 public void Dispose(){strengthen.End();riftPanel.Close();lifetime.Cancel();listener.Stop();}

 [DllImport("iphlpapi.dll",SetLastError=true)]static extern uint GetExtendedTcpTable(nint table,ref int size,bool order,int family,int tableClass,int reserved);

 static int Owner(int peerPort){int n=0;GetExtendedTcpTable(0,ref n,false,2,5,0);nint buffer=Marshal.AllocHGlobal(n);try{if(GetExtendedTcpTable(buffer,ref n,false,2,5,0)!=0)return 0;int rows=Marshal.ReadInt32(buffer);for(int i=0;i<rows;i++){nint row=buffer+4+24*i;int port=Marshal.ReadInt32(row,8);port=((port&255)<<8)|((port>>8)&255);int remote=Marshal.ReadInt32(row,16);remote=((remote&255)<<8)|((remote>>8)&255);if(port==peerPort&&remote==8701)return Marshal.ReadInt32(row,20);}return 0;}finally{Marshal.FreeHGlobal(buffer);}}

}








// One ring per launched game. No player IDs, endpoints, raw data or exception messages.
internal sealed class ConnectionHistory {
 internal volatile int Up=-1, Down=-1, LastMappedWrite=-1;
 internal volatile string DownStage="starting", UpStage="starting";
 internal volatile int LastUpWrite=-1, Scene=-1;
 readonly long startTick=Environment.TickCount64;
 readonly Queue<Step> events=new(32);
 internal void Observe(ushort op,ReadOnlySpan<byte> b){
   int code;
   switch(op){
    case 39 when b.Length>=6: Scene=BinaryPrimitives.ReadInt32LittleEndian(b[2..]);code=Scene;break;
    case 9 when b.Length==14:code=BinaryPrimitives.ReadUInt16LittleEndian(b[2..]);break;
    case 65 when b.Length>=8:code=BinaryPrimitives.ReadUInt16LittleEndian(b[6..]);if(code!=3380)return;break;
    case 94 when b.Length==25:case 97 when b.Length==28:code=BinaryPrimitives.ReadUInt16LittleEndian(b[6..]);if(code is not (3890 or 3891 or 3894))return;break;
    case 95 or 96 when b.Length>=15:code=BinaryPrimitives.ReadUInt16LittleEndian(b[8..]);if(code is not (3890 or 3891 or 3894))return;break;
    case 116 when b.Length==21:code=BinaryPrimitives.ReadUInt16LittleEndian(b[6..]);if(code!=38910)return;break;
    case 123 when b.Length==30:code=BinaryPrimitives.ReadUInt16LittleEndian(b[12..]);if(code is <38941 or >38943)return;break;
    case 41 or 44 or 52 or 55 or 135:code=0;break;
    default:return;
   }
   lock(recent){
    if(events.Count==32)events.Dequeue();
    events.Enqueue(new(Environment.TickCount64,"event",op,code));
   }
 }
 int hpRejected;
 readonly Queue<(long tick,bool missingId,int hp,int max)> hpSamples=new(8);
 internal void RejectedHp(ReadOnlySpan<byte> b){
  lock(recent){
   if(hpSamples.Count==8)hpSamples.Dequeue();
   hpSamples.Enqueue((Environment.TickCount64,BinaryPrimitives.ReadUInt32LittleEndian(b[2..])==0,
     BinaryPrimitives.ReadInt32LittleEndian(b[6..]),BinaryPrimitives.ReadInt32LittleEndian(b[10..])));
   hpRejected++;
  }
  Mark("rejected",78,14);
 }
 readonly record struct Step(long Tick,string Kind,int Opcode,int Size);
 readonly Queue<Step> recent=new(48);
 internal void Mark(string kind,int opcode,int size){
  lock(recent){
   if(recent.Count==48)recent.Dequeue();
   recent.Enqueue(new(Environment.TickCount64,kind,opcode,size));
  }
 }
 internal void Save(int pid,string firstStream,Exception? error,string? directory=null){
  try {
   var root=directory??Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
       "CQYHLauncher","ConnectionReports");
   var utc=DateTime.UtcNow;
   Step[] steps,details;lock(recent){steps=recent.ToArray();details=events.ToArray();}
   var socket=error as SocketException ?? error?.InnerException as SocketException;
   var stage=firstStream=="server-to-game"?DownStage:UpStage;
   var cause=error switch {
      EndOfStreamException=>"peer-eof",
      InvalidDataException=>"frame-rejected",
      OperationCanceledException=>"cancelled",
      null=>"completed",
      _ when socket!=null=>"socket-error",
      _=>"bridge-error"
   };
   var rule=error is InvalidDataException ? error.Message switch {
       "HP fields" or "MP fields" or "Freeze state boundary" or "Legacy combat flags" or "Hit result boundary" or "Cast result target boundary" or "Backend frame length" or "Variable upstream packet boundary" => error.Message,
       string m when m.StartsWith("Unmapped backend frame ",StringComparison.Ordinal) => "unmapped-backend",
       _=>"other-validation"
   }:null;
   object hpGuard;
   lock(recent)hpGuard=new {count=hpRejected,samples=hpSamples.Select(s=>new{s.tick,s.missingId,s.hp,s.max}).ToArray()};
   var data=new { utc,rule,hpGuard,local=utc.ToLocalTime().ToString("yyyy-MM-dd HH:mm:ss.fff zzz"),pid,firstStream,cause,stage,
      build=typeof(ConnectionHistory).Assembly.GetName().Version?.ToString(),scene=Scene,upStage=UpStage,lastUpWrite=LastUpWrite,
      durationMs=Environment.TickCount64-startTick,events=details.Select(e=>new{tick=e.Tick,opcode=e.Opcode,code=e.Size}).ToArray(),
      end=error?.GetType().Name??"completed",
      socket=socket?.SocketErrorCode.ToString(), lastUp=Up, lastDown=Down, downStage=DownStage, lastMappedWrite=LastMappedWrite,
      tick=Environment.TickCount64, recent=steps };
   Directory.CreateDirectory(root);
   var file=$"connection-{utc:yyyyMMdd-HHmmss}-{pid}-{Guid.NewGuid().ToString("N")[..8]}.json";
   File.WriteAllText(Path.Combine(root,file),System.Text.Json.JsonSerializer.Serialize(data,new System.Text.Json.JsonSerializerOptions{WriteIndented=true}));
   foreach(var f in new DirectoryInfo(root).EnumerateFiles("connection-*.json")
      .Where(x=>System.Text.RegularExpressions.Regex.IsMatch(x.Name,@"^connection-\d{8}-\d{6}-\d+-[a-f0-9]{8}\.json$"))
      .OrderByDescending(x=>x.LastWriteTimeUtc).Skip(12))f.Delete();
  } catch { /* Ending the session must never depend on diagnostic storage. */ }
 }
}

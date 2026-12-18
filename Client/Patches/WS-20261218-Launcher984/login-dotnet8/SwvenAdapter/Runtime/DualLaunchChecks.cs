using System.Net.Sockets;
using System.Diagnostics;

static class DualLaunchChecks
{
    public static async Task Run()
    {
        int n=0;
        void Check(bool value){n++;if(!value)throw new Exception("Dual launch check "+n);}
        var directory=Path.Combine(Path.GetTempPath(),"swven-dual-"+Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(directory);
        var ini=Path.Combine(directory,"IP.ini");File.WriteAllBytes(ini,[1,2,3]);
        try {
            using(var first=new StartupLease(directory)) {
                bool blocked=false;try{using var overlap=new StartupLease(directory);}catch(InvalidOperationException){blocked=true;}Check(blocked);
                first.WriteEntry(ini,[1,2,3],[4,5]);Check(File.ReadAllBytes(ini).SequenceEqual(new byte[]{4,5}));
            }
            Check(File.ReadAllBytes(ini).SequenceEqual(new byte[]{1,2,3}));
            using(var second=new StartupLease(directory)) {second.WriteEntry(ini,[1,2,3],[4,5]);File.WriteAllBytes(ini,[9]);}
            Check(File.ReadAllBytes(ini).SequenceEqual(new byte[]{9}));
            StartupLease.ValidateCount(0);StartupLease.ValidateCount(1);Check(true);
            foreach(int count in new[]{2,3}) {bool rejected=false;try{StartupLease.ValidateCount(count);}catch(InvalidOperationException){rejected=true;}Check(rejected);}
            // Real local sockets: the first verified child keeps its established
            // connection while the second listener binds8701. No backend login,
            // accounts or tickets are used by this fixture.
            using var codec1=new RsaFrameCodec();using var codec2=new RsaFrameCodec();
            var signal1=new TaskCompletionSource(TaskCreationOptions.RunContinuationsAsynchronously);
            var signal2=new TaskCompletionSource(TaskCreationOptions.RunContinuationsAsynchronously);
            using var bridge1=new OwnedLoginBridge(()=>throw new Exception("Must not authenticate"),_=>{},codec1,startupConnected:()=>signal1.TrySetResult());
            bridge1.ClientPid=Environment.ProcessId;var task1=bridge1.Run();
            using var client1=new TcpClient();await client1.ConnectAsync("127.0.0.1",8701);await signal1.Task.WaitAsync(TimeSpan.FromSeconds(3));Check(client1.Connected);
            using var bridge2=new OwnedLoginBridge(()=>throw new Exception("Must not authenticate"),_=>{},codec2,startupConnected:()=>signal2.TrySetResult());
            bridge2.ClientPid=Environment.ProcessId;var task2=bridge2.Run();
            using var client2=new TcpClient();await client2.ConnectAsync("127.0.0.1",8701);await signal2.Task.WaitAsync(TimeSpan.FromSeconds(3));Check(client1.Connected&&client2.Connected);
            await client1.GetStream().WriteAsync(new byte[4]);await client2.GetStream().WriteAsync(new byte[4]);await Task.WhenAll(task1,task2).WaitAsync(TimeSpan.FromSeconds(3));Check(true);
            bool wrongAccepted=false;
            using var rejectedBridge=new OwnedLoginBridge(()=>throw new Exception("Must not authenticate"),_=>{},codec1,startupConnected:()=>wrongAccepted=true);
            rejectedBridge.ClientPid=int.MaxValue;var rejectedTask=rejectedBridge.Run();using var wrongClient=new TcpClient();await wrongClient.ConnectAsync("127.0.0.1",8701);await rejectedTask.WaitAsync(TimeSpan.FromSeconds(3));Check(!wrongAccepted);
            Console.WriteLine("Dual launch checks passed: "+n+"; exclusive startup, exact restoration, external edits, two live socket isolation, PID rejection, third-game cap.");
        } finally { foreach(var file in Directory.GetFiles(directory))File.Delete(file);Directory.Delete(directory); }
    }
}

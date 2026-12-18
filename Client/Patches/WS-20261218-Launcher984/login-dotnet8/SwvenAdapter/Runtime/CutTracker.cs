using System.Diagnostics;
using System.Threading.Channels;

// One worker per owned game. The network loop never waits for the HUD.
sealed class CutTracker(string output, Action<string> send, CancellationToken stop)
{
    readonly Channel<(int scene,long at,ClassicHooks.CutHit hit)> queue=
        Channel.CreateBounded<(int,long,ClassicHooks.CutHit)>(new BoundedChannelOptions(64){
            FullMode=BoundedChannelFullMode.DropOldest,SingleReader=true});
    int scene,started;
    public void Enter(int pid){
        Interlocked.Increment(ref scene);
        queue.Writer.TryWrite(default);
        if(pid>0 && Interlocked.Exchange(ref started,1)==0)_=Task.Run(()=>Run(pid));
    }
    public void Leave(){
        Interlocked.Increment(ref scene);
        queue.Writer.TryWrite(default);
    }
    public void Hit(ClassicHooks.CutHit hit)=>queue.Writer.TryWrite((Volatile.Read(ref scene),Environment.TickCount64,hit));
    void Note(string text){
        try{File.WriteAllText(Path.Combine(output,"cut-hud.log"),text);}catch(IOException){}catch(UnauthorizedAccessException){}
    }
    async Task Run(int pid){
        try{
            using var process=Process.GetProcessById(pid);
            int epoch=-1;long retry=0;bool reported=false;
            OwnedReflection.HeadPosition? locate=null;
            var active=new Dictionary<uint,(long until,CutAnchor pos)>();
            var waiting=new List<(long at,ClassicHooks.CutHit hit)>();
            while(!stop.IsCancellationRequested){
                var now=Environment.TickCount64;
                if(epoch!=Volatile.Read(ref scene)){
                    epoch=Volatile.Read(ref scene);
                    active.Clear();waiting.Clear();locate=null;retry=now+300;
                    send($"CQYH.CUT {pid} 0 0 0 0 0 0");
                }
                if(locate==null && now>=retry){
                    try{
                        locate=OwnedReflection.BindHud(output,process,stop);
                        Note("Scene HUD ready");reported=false;
                    }catch(Exception e) when(e is not OperationCanceledException && e is not OutOfMemoryException){
                        Note("HUD bind: "+e.GetType().Name);retry=Environment.TickCount64+5000;
                    }
                    now=Environment.TickCount64;
                }
                while(queue.Reader.TryRead(out var e))
                    if(e.scene==epoch && now-e.at<280 && waiting.Count<48)waiting.Add((e.at,e.hit));
                bool Find(uint id,out CutAnchor p){
                    p=default;
                    try{return locate!=null && locate(id,out p);}
                    catch(InvalidDataException){return false;}
                }
                void Emit(uint id,int amount,CutAnchor a,bool critical=false){
                    if(epoch==Volatile.Read(ref scene))
                        send(FormattableString.Invariant($"CQYH.CUT {pid} {id} {amount} {a.X} {a.Y} {a.Axis} {(critical?1:0)}"));
                }
                foreach(uint id in active.Keys.ToArray()){
                    var prev=active[id];
                    if(now>prev.until){active.Remove(id);continue;}
                    if(Find(id,out var p) && p!=prev.pos){
                        Emit(id,0,p);active[id]=(prev.until,p);
                    }
                }
                for(int i=0;i<waiting.Count;){
                    var e=waiting[i];uint id=e.hit.Target;
                    if(now-e.at>=280){waiting.RemoveAt(i);continue;}
                    if(!Find(id,out var p)){
                        if(!active.TryGetValue(id,out var old)){i++;continue;}
                        p=old.pos; // Last visible anchor of this very same victim on a lethal hit.
                    }
                    if(active.Count<20||active.ContainsKey(id)){
                        Emit(id,e.hit.Amount,p,e.hit.Critical);active[id]=(now+900,p);
                        if(!reported){Note("Target anchor delivered");reported=true;}
                    }
                    waiting.RemoveAt(i);
                }
                if(locate!=null&&active.Count==0&&waiting.Count==0){
                    // No polling of game objects while idle. Scene changes wake the worker.
                    await queue.Reader.WaitToReadAsync(stop);
                }else await Task.Delay(active.Count==0&&waiting.Count==0?100:32,stop);
            }
        }catch(OperationCanceledException){}
         catch(Exception ex) when(ex is not OutOfMemoryException){Note("HUD paused: "+ex.GetType().Name);}
    }
}


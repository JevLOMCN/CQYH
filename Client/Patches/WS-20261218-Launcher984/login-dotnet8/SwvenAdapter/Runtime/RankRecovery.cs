using System.Buffers.Binary;
using System.Text;

// Per connection. Only WS904 (read-only rank page) may ever enter this queue.
// The server sends identities before 662; 662 lacks a page index. Keep at
// most one in flight and replace intermediate clicks by the latest selection.
internal sealed class RankRecovery
{
    sealed record Page(int Type,int Number,byte[] Wire,bool Retry,long Epoch);
    readonly object sync=new();
    readonly SemaphoreSlim wake=new(0,1);
    Page? active,pending;
    long sent,next,epoch;
    bool dirty;
    static long Now=>Environment.TickCount64;
    void Signal(){ if(wake.CurrentCount==0)wake.Release(); }
    public void Reset(){
        lock(sync){active=pending=null;next=0;dirty=false;++epoch;Signal();}
    }
    public void Request(byte[] wire){
        if(wire.Length!=10 || BinaryPrimitives.ReadUInt16LittleEndian(wire)!=904)
            throw new InvalidDataException("Unexpected rank request");
        byte[] plain=(byte[])wire.Clone();
        for(int i=4;i<10;i++)plain[i]^=129;
        int type=BinaryPrimitives.ReadInt32LittleEndian(plain.AsSpan(2));
        int page=BinaryPrimitives.ReadInt32LittleEndian(plain.AsSpan(6));
        if((uint)type>=89 || (uint)page>=500){GuiTransitionMonitor.RankEvent("rank.invalid-request");return;}
        lock(sync){
            if(active is {} a && a.Type==type && a.Number==page && Now-sent<3500){
                pending=null;GuiTransitionMonitor.RankEvent("rank.coalesced");return;
            }
            pending=new(type,page,(byte[])wire.Clone(),false,epoch);Signal();
        }
    }
    // The caller already read the exact known frame boundary. Never skip bytes
    // in the stream or try to resynchronize unknown layouts.
    public bool Allow(ReadOnlySpan<byte> p,bool slow){
        bool valid;
        try {valid=SwvenRankingCodec.TryDown(p,out _,out _);}
        catch(Exception ex) when(ex is InvalidDataException or DecoderFallbackException){
            valid=false;GuiTransitionMonitor.RankEvent("rank.quarantined");
        }
        int id=BinaryPrimitives.ReadUInt16LittleEndian(p);
        lock(sync){
            if(id==905){
                if(active!=null && (!valid || slow))dirty=true;
                return valid && (active==null || (!dirty && pending==null));
            }
            if(id!=662)return valid;
            if(active is not {} a || (valid && p[2]!=a.Type)){
                GuiTransitionMonitor.RankEvent("rank.stale");return false;
            }
            bool good=valid && !dirty && !slow && pending==null;
            active=null;dirty=false;
            if(!good && pending==null && !a.Retry){
                pending=a with {Retry=true};
                next=Now+350;GuiTransitionMonitor.RankEvent("rank.refresh-queued");
            }
            Signal();return good;
        }
    }
    public async Task Run(Func<byte[],CancellationToken,ValueTask> write,Func<bool> busy,CancellationToken token){
        try {
            while(!token.IsCancellationRequested){
                int delay=Timeout.Infinite;
                ValueTask send=default;
                lock(sync){
                    long now=Now;
                    if(active!=null && now-sent>=3500){
                        active=null;dirty=false;GuiTransitionMonitor.RankEvent("rank.timeout");
                    }
                    if(active!=null) delay=(int)Math.Max(1,3500-(now-sent));
                    else if(pending is {} q){
                        if(q.Epoch!=epoch)pending=null;
                        else if(busy())delay=100;
                        else if(now<next)delay=(int)(next-now);
                        else {
                            active=q;pending=null;sent=now;next=now+200;
                            GuiTransitionMonitor.RankEvent(q.Retry?"rank.refresh":"rank.sent");
                            send=write(q.Wire,token);delay=3500;
                        }
                    }
                }
                await send.ConfigureAwait(false);
                await wake.WaitAsync(delay,token).ConfigureAwait(false);
            }
        } catch(OperationCanceledException) when(token.IsCancellationRequested){}
    }
}

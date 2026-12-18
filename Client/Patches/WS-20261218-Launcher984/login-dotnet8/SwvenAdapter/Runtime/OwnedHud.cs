using System.Diagnostics;
using System.Security.Cryptography;
using System.Text;
using System.Numerics;

static partial class OwnedReflection {
    internal delegate bool HeadPosition(uint target,out CutAnchor anchor);
    // Invoked only on the session HUD worker after scene entry. No game writes.
    internal static HeadPosition BindHud(string output,Process process,CancellationToken ct){
    if (process.Id!=int.Parse(File.ReadAllText(Path.Combine(output,"owned-client.pid")))) throw new InvalidDataException("Window mismatch");
  string expected=Path.Combine(OwnedClientDirectory.Read(output),"Binaries","Win64","MMOGame-Win64-Shipping.exe");
  if(!string.Equals(process.MainModule?.FileName,expected,StringComparison.OrdinalIgnoreCase))throw new InvalidOperationException("Owned target mismatch");
  using(var file=File.OpenRead(expected))if(Convert.ToHexString(SHA256.HashData(file))!="084CECE9319D45D5DCD9702C79D7C78DC922C0ADE300C965ED1B32B5D058D26E")throw new InvalidDataException("Version mismatch");
  byte[] Read(long address,int n){var b=new byte[n];if(address<0x10000||!ReadProcessMemory(process.Handle,(nint)address,b,(nuint)n,out var read)||read!=(nuint)n)throw new InvalidDataException("Unreadable metadata range");return b;}
  long image=process.MainModule!.BaseAddress.ToInt64();var gn=Read(image+0x2659bb0,16);long names=BitConverter.ToInt64(gn);int nameCount=BitConverter.ToInt32(gn,8),nameCap=BitConverter.ToInt32(gn,12);
  if(nameCount<1||nameCount>4000000||nameCap<nameCount||nameCap>4000000)throw new InvalidDataException("GNames bounds");
  var namePointers=Read(names,nameCount*8);var cache=new Dictionary<int,string>();
  string Name(int index){if(index<0||index>=nameCount)return "<invalid>";if(cache.TryGetValue(index,out var value))return value;long entry=BitConverter.ToInt64(namePointers,index*8);if(entry<0x10000)return "<null>";
   var b=Read(entry,256);bool wide=(BitConverter.ToInt32(b,8)&1)!=0;int end=20;if(wide){while(end+1<b.Length&&(b[end]!=0||b[end+1]!=0))end+=2;value=Encoding.Unicode.GetString(b,20,end-20);}else{while(end<b.Length&&b[end]!=0)end++;value=Encoding.UTF8.GetString(b,20,end-20);}cache[index]=value;return value;
  }
  if(Name(0)!="None")throw new InvalidDataException("GNames None identity");
  var go=Read(image+0x26d9cd8,16);long objects=BitConverter.ToInt64(go);int count=BitConverter.ToInt32(go,8),capacity=BitConverter.ToInt32(go,12);
  if(count<100||count>2000000||capacity<count||capacity>2000000)throw new InvalidDataException("GObjects bounds");
  var pointers=Read(objects,count*8);var paths=new Dictionary<long,string>();
  string ObjectName(byte[] b){var name=Name(BitConverter.ToInt32(b,0x48));int number=BitConverter.ToInt32(b,0x4c);return number>0?name+"_"+(number-1):name;}
  string PathName(long address){if(paths.TryGetValue(address,out var found))return found;var seen=new HashSet<long>();var parts=new List<string>();long at=address;while(at!=0&&seen.Add(at)&&parts.Count<32){var h=Read(at,0x60);parts.Add(ObjectName(h));at=BitConverter.ToInt64(h,0x40);}parts.Reverse();return paths[address]=string.Join('.',parts);}

        var fields=new Dictionary<string,(int offset,int size)>{
            ["Engine.Actor.WorldInfo"]=(284,8), ["Engine.Actor.Location"]=(128,12),
            ["Engine.Controller.Pawn"]=(584,8), ["Engine.PlayerController.Player"]=(1076,8),
            ["Engine.PlayerController.PlayerCamera"]=(1084,8), ["Engine.Camera.CameraCache"]=(1036,32),
            ["Engine.Pawn.NextPawn"]=(620,8), ["Engine.WorldInfo.PawnList"]=(1608,8),
            ["Engine.LocalPlayer.AspectRatioAxisConstraint"]=(1008,1),
            ["MMOGame.MMOActor.ServerID"]=(2728,4), ["MMOGame.MMOActor.UseingAvatar"]=(1460,8),
            ["MMOGame.AvatarData.CollisionHeight"]=(340,4), ["MMOGame.AvatarData.HintNameOffsetZ"]=(208,4)
        };
        var namesNeeded=fields.Keys.Select(k=>k.Split('.').Last()).ToHashSet(StringComparer.OrdinalIgnoreCase);
        long controller=0,cameraClass=0,npcClass=0,playerClass=0,localClass=0,controllerClass=0;
        for(int i=0;i<count;i++){
            if((i&1023)==0)ct.ThrowIfCancellationRequested();
            long addr=BitConverter.ToInt64(pointers,i*8);if(addr<0x10000)continue;
            try{
                var h=Read(addr,0x60);if(BitConverter.ToInt32(h,0x38)!=i)continue;
                string name=Name(BitConverter.ToInt32(h,0x48));
                if(name is "MMOPlayerController" or "NPC" or "MMOPlayer" or "MMOPlayerCamera" or "LocalPlayer"){
                    string path=PathName(addr);
                    if(path=="MMOGame.NPC")npcClass=addr;
                    if(path=="MMOGame.MMOPlayer")playerClass=addr;
                    if(path=="MMOGame.MMOPlayerController")controllerClass=addr;
                    if(path=="MMOGame.MMOPlayerCamera")cameraClass=addr;
                    if(path=="Engine.LocalPlayer")localClass=addr;
                    if(name=="MMOPlayerController" && PathName(BitConverter.ToInt64(h,0x50))=="MMOGame.MMOPlayerController"
                       && BitConverter.ToInt64(Read(addr+1076,8))!=0)controller=addr;
                }
                if(!namesNeeded.Contains(name))continue;
                var prop=PathName(addr);
                if(!fields.TryGetValue(prop,out var spec))continue;
                var p=Read(addr,0xa0);
                if(BitConverter.ToInt32(p,0x9c)==spec.offset && BitConverter.ToInt32(p,0x7c)==spec.size)
                    fields.Remove(prop);
            }catch(InvalidDataException){}
        }
        if(fields.Count!=0||controller==0||cameraClass==0||npcClass==0||localClass==0||controllerClass==0)
            throw new InvalidDataException("HUD metadata unavailable: "+string.Join(',',fields.Keys));
        long Ptr(long address,int offset){
            if(address<0x10000)throw new InvalidDataException();
            return BitConverter.ToInt64(Read(address+offset,8));
        }
        static Vector3 Vec(byte[] data,int i)=>new(BitConverter.ToSingle(data,i),BitConverter.ToSingle(data,i+4),BitConverter.ToSingle(data,i+8));
        bool Matches(long type,uint id)=>id!=0 && type!=0 && ((id>>28)==1 ? type==npcClass : (id>>28)==0 && type==playerClass);
        bool Same(long actor,uint target,long world)=>actor>=0x10000&&Matches(Ptr(actor,0x50),target)&&Ptr(actor,284)==world&&
            BitConverter.ToUInt32(Read(actor+2728,4))==target;
        var known=new Dictionary<uint,long>();
        long lastWorld=0;
        long lastSearch=-1000;
        return (uint target,out CutAnchor anchor)=>{
            anchor=default;
            if(target==0||target>>28>1||ct.IsCancellationRequested||Ptr(controller,0x50)!=controllerClass)return false;
            var world=Ptr(controller,284);var local=Ptr(controller,1076);var cam=Ptr(controller,1084);
            if(world<0x10000||Ptr(cam,0x50)!=cameraClass||Ptr(local,0x50)!=localClass)return false;
            if(lastWorld!=world){known.Clear();lastWorld=world;lastSearch=-1000;}
            if(!known.TryGetValue(target,out var actor)||!Same(actor,target,world)){
                long now=Environment.TickCount64;if(now-lastSearch<60)return false;
                known.Clear();lastSearch=now;
                long p=Ptr(world,1608);
                for(int i=0;i<1024&&p>=0x10000;i++){
                    var type=Ptr(p,0x50);
                    if(type!=0 && (type==npcClass||type==playerClass)){
                        var id=BitConverter.ToUInt32(Read(p+2728,4));
                        if(Matches(type,id))known[id]=p;
                    }
                    long next=Ptr(p,620);if(p==next)break;p=next;
                }
                if(!known.TryGetValue(target,out actor)||!Same(actor,target,world))return false;
            }
            var location=Vec(Read(actor+128,12),0);
            var avatar=Ptr(actor,1460);
            if(avatar<0x10000)return false;
            float height=BitConverter.ToSingle(Read(avatar+340,4)),offset=BitConverter.ToSingle(Read(avatar+208,4));
            if(height is <=0 or >10000||MathF.Abs(offset)>5000||!Same(actor,target,world)||Ptr(actor,1460)!=avatar)return false;
            // MMOUISceneHint::UpdateHints_NPC uses this head height.
            location.Z+=1.2f*height+offset;
            var pov=Read(cam+1036,32);int axis=Read(local+1008,1)[0];
            return CutAnchor.Project(location-Vec(pov,4),BitConverter.ToInt32(pov,16),BitConverter.ToInt32(pov,20),
                BitConverter.ToInt32(pov,24),BitConverter.ToSingle(pov,28),axis,out anchor);
        };
    }
}


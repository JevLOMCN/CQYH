using System.Buffers.Binary;
using System.Security.Cryptography;
using System.Text;

// Only a display hint for an existing character on this realm. Source is the
// owner's validated 419 wardrobe, never a nearby actor's scene appearance.
sealed class RoleHead {
    readonly string directory;
    readonly Dictionary<uint,string> paths=new();
    static uint U32(ReadOnlySpan<byte>b,int at)=>BinaryPrimitives.ReadUInt32LittleEndian(b[at..]);
    public RoleHead(string realm,string? local=null){
        var key=Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(realm)));
        directory=Path.Combine(local??Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"CQYHLauncher","RoleHeads",key);
    }
    static bool Supported(uint id)=>id is 5 or 23 or 26 or 32;
    static bool Valid(uint until,long now)=>until==0||until>now;
    public void Project(byte[] packet,long now){
        if(packet.Length<2)return;
        var op=BinaryPrimitives.ReadUInt16LittleEndian(packet);
        var create=op==1005;
        if(create?packet.Length!=96:op!=1004||packet.Length!=849||packet[2]>9)return;
        if(!create)paths.Clear();
        int count=create?1:packet[2];
        for(int i=0;i<count;i++){
            var row=packet.AsSpan((create?2:3)+94*i,94);
            uint role=U32(row,0);
            if(role==0||row[93]!=0)continue;
            Span<byte> key=new byte[31];
            row[..29].CopyTo(key);row.Slice(61,2).CopyTo(key[29..]);
            var path=Path.Combine(directory,Convert.ToHexString(SHA256.HashData(key))+".head");
            paths[role]=path;
            try{
                if(create){File.Delete(path);continue;}
                if(!File.Exists(path))continue;
                using var file=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.ReadWrite|FileShare.Delete);
                var data=new byte[5];
                if(file.Length!=5)continue;
                file.ReadExactly(data);
                if(Supported(data[0])&&Valid(U32(data,1),now))row[93]=data[0];
            }catch(Exception e)when(e is IOException or UnauthorizedAccessException){}
        }
    }
    public void Observe(uint owner,ReadOnlySpan<byte> p,long now){
        if(!paths.TryGetValue(owner,out var path)||p.Length<436||
           BinaryPrimitives.ReadUInt16LittleEndian(p)!=419||
           BinaryPrimitives.ReadUInt16LittleEndian(p[2..])!=p.Length)return;
        uint n=U32(p,4),cnt=U32(p,432);
        if(n>100||cnt>100||p.Length!=436+cnt*8)return;
        uint id=U32(p,408),until=0;
        bool listed=false,found=false;
        for(int i=0;i<n;i++)if(U32(p,8+i*4)==id)listed=true;
        for(int i=0;i<cnt;i++)if(U32(p,436+8*i)==id){until=U32(p,440+8*i);found=true;}
        try{
            if(!Supported(id)||U32(p,420)!=1||!listed||!found||!Valid(until,now)){
                File.Delete(path);return;
            }
            Directory.CreateDirectory(directory);
            var tmp=path+"."+Guid.NewGuid().ToString("N")+".tmp";
            byte[] data=[(byte)id,0,0,0,0];BinaryPrimitives.WriteUInt32LittleEndian(data.AsSpan(1),until);
            File.WriteAllBytes(tmp,data);
            File.Move(tmp,path,true);
        }catch(Exception e)when(e is IOException or UnauthorizedAccessException){}
    }
}

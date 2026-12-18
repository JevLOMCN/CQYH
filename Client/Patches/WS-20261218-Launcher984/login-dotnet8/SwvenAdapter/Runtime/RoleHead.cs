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
    static bool Supported(uint id)=>id is 2 or 5 or 8 or 11 or 14 or 17 or 20 or 23 or 26 or 29 or 32;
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
            if(role==0||row[93]!=0||row[60]!=0)continue;
            Span<byte> key=new byte[31];
            row[..29].CopyTo(key);row.Slice(61,2).CopyTo(key[29..]);
            var path=Path.Combine(directory,Convert.ToHexString(SHA256.HashData(key))+".head");
            paths[role]=path;
            try{
                if(create){File.Delete(path+".wing");File.Delete(path);continue;}
                if(File.Exists(path)){
                using var file=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.ReadWrite|FileShare.Delete);
                var data=new byte[5];
                if(file.Length==5){
                file.ReadExactly(data);
                if(Supported(data[0])&&Valid(U32(data,1),now))row[93]=data[0];
                }}
                // Existing hints retain their original encoding for the four legacy heads.
                // No change to the role packet sent by the game server.
                if(!File.Exists(path+".wing"))continue;
                using var wing=new FileStream(path+".wing",FileMode.Open,FileAccess.Read,FileShare.ReadWrite|FileShare.Delete);
                if(wing.Length!=2)continue;
                int form=wing.ReadByte();
                if(form<1||form>26||wing.ReadByte()!=(form^255))continue;
                int head=row[93] switch {5=>1,23=>2,26=>3,32=>4,_=>0};
                // Local OWNROLE1 only. Reserve the final unused name-gap byte for
                // the seven additional heads when both fields are needed.
                if(head==0&&Supported(row[93]))row[60]=row[93];
                row[93]=checked((byte)(126+head*26+form-1));
            }catch(Exception e)when(e is IOException or UnauthorizedAccessException){}
        }
    }
    // Only called after validation of the selected owner's full 392 snapshot.
    // Never learn a form from nearby actors' 393 appearance messages.
    public void ObserveWing(uint owner,ReadOnlySpan<byte> payload){
        if(!paths.TryGetValue(owner,out var path)||payload.Length<28)return;
        uint enabled=U32(payload,0),id=U32(payload,4),count=U32(payload,24);
        if(enabled>1||count>31||payload.Length!=28+4*count)return;
        if(id!=0){
            if(id<39501||id>39526)return;
            bool owned=false;
            for(int i=0;i<count;i++)if(U32(payload,28+4*i)==id)owned=true;
            if(!owned)return;
        }
        path+=".wing";
        try{
            if(enabled==0||id==0){File.Delete(path);return;}
            Directory.CreateDirectory(directory);
            byte form=(byte)(id-39500);
            string temp=path+"."+Guid.NewGuid().ToString("N")+".tmp";
            try{
                File.WriteAllBytes(temp,[form,(byte)(form^255)]);
                File.Move(temp,path,true);
            }finally{if(File.Exists(temp))File.Delete(temp);}
        }catch(Exception e)when(e is IOException or UnauthorizedAccessException){}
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

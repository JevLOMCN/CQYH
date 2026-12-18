using System.Buffers.Binary;

// One connection, one selected role. Only read ranks from the world server.
sealed class NativeStrength {
    static readonly uint[] spells=[1132,1135,2738,2741,1732,1733,2143,2144,3101,3104,1304,1305,3303,3304];
    internal static ReadOnlyMemory<byte> Query {get;}=new byte[]{0x8a,3,6,0,0x8c,0x83};
    internal SkillRows? rows;
    internal void Begin(string root){lock(books){rows=new();rows.Begin(root);}}
    internal void End(){lock(books){entered=ready=false;rows?.Dispose();}}
    readonly HashSet<int> books=new();
    int job=-1;
    bool entered,ready;
    public void Select(int cls){
        lock(books){job=cls is >=0 and <7?cls:-1;entered=ready=false;books.Clear();rows?.Clear();}
    }
    public void Reset()=>Select(-1);
    public bool Enter(){
        lock(books){if(job<0||entered)return false;return entered=true;}
    }
    public bool Accept(int op,ReadOnlySpan<byte> body=default){
        lock(books){
            if(!entered)return false;
            if(op==435)ready=true;
            if(!ready||op is not (434 or 435))return false;
            rows?.Feed(job,op,body);return true;
        }
    }
    public void Item(byte bag,byte pos,uint template){
        lock(books){
            if(template==0&&bag==0&&pos==0){books.Clear();return;}
            int k=bag*256+pos;
            if(template is >=38001 and <=38014)books.Add(k);else books.Remove(k);
        }
    }
    public void Move(int op,ReadOnlySpan<byte> b){
        lock(books){
            int k=b[2]*256+b[3];
            bool a=books.Remove(k);
            if(op==129){
                int to=b[4]*256+b[5];
                if(books.Remove(to))books.Add(k);
                if(a)books.Add(to);
            }
        }
    }
    public bool Book(ReadOnlySpan<byte> wire){
        lock(books)return entered&&wire.Length==4&&books.Contains(wire[2]*256+wire[3]);
    }
    public bool Command(Span<byte> wire){
        lock(books){
            if(!ready||rows?.Ready==false||wire.Length!=6||BinaryPrimitives.ReadUInt16LittleEndian(wire) is not (371 or 373))return false;
            uint id=BinaryPrimitives.ReadUInt32LittleEndian(wire[2..])^0x81810000u;
            if(id is 1 or 2)return true;
            int slot=Array.IndexOf(spells,id,job*2,2);
            if(slot<0)return false;
            BinaryPrimitives.WriteUInt32LittleEndian(wire[2..],(uint)(1+slot%2)^0x81810000u);
            return true;
        }
    }
}

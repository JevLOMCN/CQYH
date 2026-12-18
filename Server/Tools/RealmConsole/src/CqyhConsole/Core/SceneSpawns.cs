using System.Buffers.Binary;
namespace CqyhConsole.Core;
public sealed class SpawnPoint
{
    public int Template {get;set;} public int Id {get;set;} public int Offset {get;set;}
    public bool Group {get;set;} public double X {get;set;} public double Y {get;set;} public double Z {get;set;}
    public int MinMs {get;set;} public int MaxMs {get;set;} public byte[]? Record {get;set;}
    public bool Enabled {get;set;}
    public int VisibilityOffset {get;set;}=-1;
    public int[] Templates {get;set;}=Array.Empty<int>();
}
public sealed class SceneSpawns
{
    readonly byte[] original; readonly List<(int Kind,byte[] Bytes)> blocks=new();
    public List<SpawnPoint> Points {get;}=new();
    public string Path {get;}
    static int I(byte[] b,int at)=>BinaryPrimitives.ReadInt32LittleEndian(b.AsSpan(at,4));
    static void W(byte[] b,int at,int n)=>BinaryPrimitives.WriteInt32LittleEndian(b.AsSpan(at,4),n);
    public SceneSpawns(string path)
    {
        Path=path;original=File.ReadAllBytes(path);
        if(original.Length<12||I(original,4)!=12)throw new InvalidDataException("仅支持已核实的SCN v12，不会写入其他版本。");
        var count=I(original,8);if(count<0||count>100||12+count*12>original.Length)throw new InvalidDataException("SCN目录无效");
        for(int k=0;k<count;k++){
            int kind=I(original,12+k*12),size=I(original,16+k*12),at=I(original,20+k*12);
            if(size<0||at<12+count*12||at>original.Length-size)throw new InvalidDataException("SCN块越界");
            var b=original.AsSpan(at,size).ToArray();blocks.Add((kind,b));
            if(kind==1){
                int n=I(b,0);if(n<0||b.Length!=4L+n*148L)throw new InvalidDataException("单点记录尺寸不是148字节");
                for(int j=0;j<n;j++){int off=4+j*148;Points.Add(new(){Template=I(b,off),Templates=new[]{I(b,off)},Id=I(b,off+4),Offset=off,Record=b.AsSpan(off,148).ToArray(),Enabled=I(b,off+60)!=0,X=I(b,off+16)/1024.0,Y=I(b,off+20)/1024.0,Z=I(b,off+24)/1024.0,MinMs=I(b,off+68),MaxMs=I(b,off+72)});}
            }
            if(kind==2){
                int pos=4,n=I(b,0);if(n<0||n>100000)throw new InvalidDataException("刷新组数无效");
                for(int a=0;a<n;a++){int mids=I(b,pos+64);pos+=68;if(mids<0||mids>100000)throw new InvalidDataException("刷新组无效");
                    for(int m=0;m<mids;m++){int visibility=pos+4;bool enabled=I(b,visibility)!=0;int minimum=I(b,pos+12),maximum=I(b,pos+16);int small=I(b,pos+60);pos+=64;if(small<0||small>100000)throw new InvalidDataException("刷新组无效");
                        for(int s=0;s<small;s++){int points=I(b,pos+4);pos+=12;
                            if(points<0||points>100000)throw new InvalidDataException("刷新点无效");
                            for(int p=0;p<points;p++){var templates=Enumerable.Range(0,4).Where(t=>I(b,pos+80+t*8)>0&&I(b,pos+84+t*8)>0).Select(t=>I(b,pos+80+t*8)).ToArray();Points.Add(new(){Group=true,Offset=pos,Id=pos,Template=templates.FirstOrDefault(I(b,pos+80)),Templates=templates,Enabled=enabled,VisibilityOffset=visibility,X=I(b,pos)/1024.0,Y=I(b,pos+4)/1024.0,Z=I(b,pos+8)/1024.0,MinMs=minimum,MaxMs=maximum});pos+=112;}
                        }
                    }
                }
                if(pos!=b.Length)throw new InvalidDataException("刷新组布局不符，已拒绝写入");
            }
        }
    }
    public SpawnPoint Add(int template,double x,double y,double z)
    {
        if(template<=0)throw new ArgumentException("模板ID无效");
        var used=Points.Where(p=>!p.Group).Select(p=>p.Id).ToHashSet();int id=Enumerable.Range(0,1024).FirstOrDefault(i=>!used.Contains(i),-1);
        if(id<0)throw new InvalidDataException("单点ID容量已满");
        var record=new byte[148];W(record,60,1);W(record,64,1);
        var point=new SpawnPoint{Template=template,Templates=new[]{template},Id=id,X=x,Y=y,Z=z,Enabled=true,MinMs=10000,MaxMs=10000,Record=record};Points.Add(point);return point;
    }
    public void SetEnabled(SpawnPoint point,bool enabled)
    {
        if(!Points.Contains(point))throw new ArgumentException("刷新点不属于当前地图");
        foreach(var p in Points.Where(p=>ReferenceEquals(p,point)||(point.Group&&p.Group&&p.VisibilityOffset==point.VisibilityOffset)))p.Enabled=enabled;
    }
    public void Save()
    {
        var changed=blocks.Select(b=>(b.Kind,Bytes:b.Bytes.ToArray())).ToList();
        var single=Points.Where(p=>!p.Group).ToArray();
        if(single.Select(p=>p.Id).Distinct().Count()!=single.Length||single.Any(p=>p.Id<0||p.Id>=1024))throw new InvalidDataException("单点ID重复或越界");
        var data=new byte[4+single.Length*148];W(data,0,single.Length);
        for(int n=0;n<single.Length;n++){var p=single[n];var b=p.Record!.ToArray();
            if(p.Template<0||(p.Template==0&&I(b,0)!=0)||p.MinMs<0||p.MaxMs<p.MinMs)throw new InvalidDataException("模板或刷新时间无效");
            W(b,0,p.Template);W(b,4,p.Id);WritePosition(b,16,p);if((I(b,60)!=0)!=p.Enabled)W(b,60,p.Enabled?1:0);W(b,68,p.MinMs);W(b,72,p.MaxMs);b.CopyTo(data,4+n*148);
        }
        int index=changed.FindIndex(b=>b.Kind==1);if(index<0){if(single.Length>0)changed.Add((1,data));}else changed[index]=(1,data);
        foreach(var p in Points.Where(p=>p.Group)){
            var b=changed.First(x=>x.Kind==2).Bytes;
            // Preserve weighted templates, group timers, AI, orientation and every unknown field.
            WritePosition(b,p.Offset,p);
            if((I(b,p.VisibilityOffset)!=0)!=p.Enabled)W(b,p.VisibilityOffset,p.Enabled?1:0);
        }
        using var stream=new MemoryStream();var header=original[..12];W(header,8,changed.Count);stream.Write(header);
        int offset=12+12*changed.Count;
        foreach(var (kind,b) in changed){var h=new byte[12];W(h,0,kind);W(h,4,b.Length);W(h,8,offset);stream.Write(h);offset+=b.Length;}
        foreach(var (_,b) in changed)stream.Write(b);
        EditableTable.SaveBytes(Path,stream.ToArray(),original);
    }
    static void WritePosition(byte[] b,int off,SpawnPoint p){W(b,off,checked((int)Math.Round(p.X*1024)));W(b,off+4,checked((int)Math.Round(p.Y*1024)));W(b,off+8,checked((int)Math.Round(p.Z*1024)));}
}

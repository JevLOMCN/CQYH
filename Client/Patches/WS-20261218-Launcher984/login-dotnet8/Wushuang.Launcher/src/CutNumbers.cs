using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
namespace Wushuang.Launcher;

// One transparent surface for all floating labels of the foreground session.
internal sealed class CutNumbers : Form
{
    [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h,out int pid);
    [DllImport("user32.dll")] static extern bool IsIconic(IntPtr h);
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr h,out Rectangle area);
    [DllImport("user32.dll")] static extern bool ClientToScreen(IntPtr h,ref Point pt);
    [DllImport("user32.dll")] static extern uint GetDpiForWindow(IntPtr h);
    [DllImport("user32.dll")] static extern bool UpdateLayeredWindow(IntPtr h,IntPtr screen,ref Point to,
        ref Size size,IntPtr dc,ref Point from,uint key,ref uint blend,uint flags);
    [DllImport("gdi32.dll")] static extern IntPtr CreateCompatibleDC(IntPtr source);
    [DllImport("gdi32.dll")] static extern IntPtr SelectObject(IntPtr dc,IntPtr obj);
    [DllImport("gdi32.dll")] static extern bool DeleteObject(IntPtr obj);
    [DllImport("gdi32.dll")] static extern bool DeleteDC(IntPtr dc);

    [DllImport("gdi32.dll")] static extern IntPtr CreateDIBSection(IntPtr dc,ref Header info,uint usage,out IntPtr bits,IntPtr section,uint offset);
    [StructLayout(LayoutKind.Sequential)] struct Header{
        internal int size,width,height;
        internal ushort planes,depth;
        internal int compression,length,x,y,used,important;
    }
    static readonly Dictionary<int,CutNumbers> sessions=new();
    static int pending;
    readonly int process;
    const int Life=810;
    readonly System.Windows.Forms.Timer timer=new(){Interval=33};
    readonly record struct Hit(long At,uint Id,int X,int Y,int Axis,int Amount,bool Critical);
    readonly List<Hit> hits=new(48);
    readonly List<(Bitmap image,Point point)> frame=new(48);
    readonly Dictionary<uint,int> stack=new();
    readonly Dictionary<(int,bool),Bitmap> sprites=new();
    IntPtr dc,image,prior;
    Bitmap? surface;
    Graphics? graphics;
    float dpi;
    long idle;
    protected override bool ShowWithoutActivation=>true;
    protected override CreateParams CreateParams {
        get {var p=base.CreateParams;p.ExStyle|=0x080800A0;return p;}
    }
    CutNumbers(int pid){
        process=pid;
        FormBorderStyle=FormBorderStyle.None;AutoScaleMode=AutoScaleMode.None;
        ShowInTaskbar=false;TopMost=true;StartPosition=FormStartPosition.Manual;
        timer.Tick+=(_,_)=>Render();
    }
    static bool Foreground(int pid,out IntPtr window){
        window=GetForegroundWindow();
        return window!=IntPtr.Zero&&!IsIconic(window)&&GetWindowThreadProcessId(window,out int actual)!=0&&actual==pid;
    }
    internal static Point? Project(Size size,int dx,int dy,int axis){
        int length=axis==0?size.Height:axis==1?size.Width:Math.Max(size.Width,size.Height);
        int x=size.Width/2+(int)Math.Round(dx*length/100000.0);
        int y=size.Height/2+(int)Math.Round(dy*length/100000.0);
        return x>=0&&x<size.Width&&y>=0&&y<size.Height ? new Point(x,y) : null;
    }

    internal static void Queue(SynchronizationContext ui,int pid,uint id,int amount,int x,int y,int axis,bool critical){
        if(pid<=0||axis is <0 or >2||amount<0||(!critical&&amount>115)||(critical&&amount==0)||x is <-200000 or >200000||y is <-200000 or >200000)return;
        if(id!=0 && (amount==0||id>>28>1||(!critical&&id>>28!=1)||!Foreground(pid,out _)))return;
        if(Interlocked.Increment(ref pending)>64){Interlocked.Decrement(ref pending);return;}
        long now=Environment.TickCount64;
        try {
            ui.Post(_state=>{
                Interlocked.Decrement(ref pending);
                sessions.TryGetValue(pid,out var f);
                try{
                    if(id==0){f?.Dispose();return;}
                    if(Environment.TickCount64-now>220||!Foreground(pid,out _))return;
                    if(f==null){f=new CutNumbers(pid);sessions.Add(pid,f);}
                    if(f.hits.Count>=48)f.hits.RemoveAt(0);
                    f.hits.Add(new(now,id,x,y,axis,amount,critical));
                    f.idle=0;f.timer.Interval=33;f.timer.Start();
                }catch(Exception){f?.Dispose();}
            },null);
        }catch(InvalidOperationException){Interlocked.Decrement(ref pending);}
    }
    // Bounds use actual glyph ink, not the font's variable spaces or side bearings.
    internal static RectangleF Draw(Graphics g,float scale,int amount,bool critical,float t,float center,float bottom){
        g.SmoothingMode=SmoothingMode.AntiAlias;
        float pulse=critical ? 1+.12f*Math.Max(0,1-t/.17f) : 1;
        float em=(critical?25:23)*scale*pulse;
        using var family=new FontFamily("Microsoft YaHei");
        using var path=new GraphicsPath();
        float Add(string value,float left){
            using var glyphs=new GraphicsPath();
            glyphs.AddString(value,family,(int)FontStyle.Bold,em,PointF.Empty,StringFormat.GenericTypographic);
            using var skew=new Matrix();
            if(critical){
                skew.Shear(-.19f,0);
                glyphs.Transform(skew);
            }
            var r=glyphs.GetBounds();
            using var move=new Matrix();
            move.Translate(left-r.Left,-r.Top-r.Height/2);
            glyphs.Transform(move);
            path.AddPath(glyphs,false);
            return left+r.Width;
        }
        float end=Add(critical?"暴击":"切割",0);
        path.AddRectangle(new RectangleF(end+6*scale,-1.5f*scale,8*scale,3*scale));
        Add(amount.ToString(System.Globalization.CultureInfo.InvariantCulture),end+20*scale);
        var b=path.GetBounds();
        using var shift=new Matrix();
        shift.Translate(center-b.Left-b.Width/2,bottom-b.Bottom);
        path.Transform(shift);
        int a=(int)(255*Math.Clamp((1-t)*3.4f,0,1));
        using var edge=new Pen(Color.FromArgb(a,critical?Color.FromArgb(42,14,4):Color.FromArgb(22,24,31)),
            (critical?4.5f:3.5f)*scale){LineJoin=LineJoin.Round};
        if(critical){
            using var glint=new Pen(Color.FromArgb(a/3,255,98,0),6.5f*scale){LineJoin=LineJoin.Round};
            g.DrawPath(glint,path);
        }
        g.DrawPath(edge,path);
        var bounds=path.GetBounds();
        if(critical){
            using var gold=new LinearGradientBrush(bounds,Color.Gold,Color.OrangeRed,90f);
            gold.InterpolationColors=new ColorBlend(4){
                Positions=new[]{0f,.32f,.62f,1f},
                Colors=new[]{Color.FromArgb(a,255,243,150),Color.FromArgb(a,255,203,59),
                    Color.FromArgb(a,255,151,20),Color.FromArgb(a,248,75,11)}};
            g.FillPath(gold,path);
        }else{
            using var white=new SolidBrush(Color.FromArgb(a,Color.White));
            g.FillPath(white,path);
        }
        return bounds;
    }

    internal static Bitmap MakeSprite(float scale,int amount,bool critical){
        using var buf=new Bitmap((int)((critical?340:180)*scale),(int)(64*scale),PixelFormat.Format32bppPArgb);
        using var g=Graphics.FromImage(buf);
        var ink=Rectangle.Ceiling(Draw(g,scale,amount,critical,.25f,buf.Width/2f,buf.Height-10*scale));
        ink.Inflate((int)(7*scale),(int)(7*scale));ink.Intersect(new Rectangle(Point.Empty,buf.Size));
        return buf.Clone(ink,PixelFormat.Format32bppPArgb);
    }
    void ClearSprites(){foreach(var b in sprites.Values)b.Dispose();sprites.Clear();}
    void Release(){
        graphics?.Dispose();graphics=null;surface?.Dispose();surface=null;
        if(prior!=IntPtr.Zero)SelectObject(dc,prior);
        if(image!=IntPtr.Zero)DeleteObject(image);
        if(dc!=IntPtr.Zero)DeleteDC(dc);
        dc=image=prior=IntPtr.Zero;
    }
    void Ensure(Size s){
        if(surface!=null&&surface.Width>=s.Width&&surface.Height>=s.Height)return;
        int w=Math.Max(surface?.Width??0,(s.Width+127)&~127),h=Math.Max(surface?.Height??0,(s.Height+127)&~127);
        Release();
        dc=CreateCompatibleDC(IntPtr.Zero);
        Header header=new(){size=40,width=w,height=-h,planes=1,depth=32};
        image=CreateDIBSection(dc,ref header,0,out var bits,IntPtr.Zero,0);
        if(dc==IntPtr.Zero||image==IntPtr.Zero||bits==IntPtr.Zero)throw new InvalidOperationException();
        prior=SelectObject(dc,image);
        if(prior==IntPtr.Zero)throw new InvalidOperationException();
        surface=new Bitmap(w,h,w*4,PixelFormat.Format32bppPArgb,bits);
        graphics=Graphics.FromImage(surface);
    }
    void Render(){
        try{
            long now=Environment.TickCount64;
            hits.RemoveAll(h=>now-h.At>=Life);
            if(hits.Count==0){
                if(Visible)Hide();
                if(idle==0){idle=now;timer.Interval=200;}
                if(now-idle>2000)Dispose();
                return;
            }
            if(!Foreground(process,out var win)||!GetClientRect(win,out var area)||area.Width<480||area.Height<320){Dispose();return;}
            float scale=Math.Clamp(GetDpiForWindow(win)/96f,1,2);
            if(dpi!=scale||sprites.Count>128){ClearSprites();dpi=scale;}
            frame.Clear();stack.Clear();
            Rectangle region=Rectangle.Empty;
            for(int i=hits.Count-1;i>=0;--i){
                var hit=hits[i];
                var head=Project(area.Size,hit.X,hit.Y,hit.Axis);
                if(head==null)continue;
                var key=(hit.Amount,hit.Critical);
                if(!sprites.TryGetValue(key,out var b))sprites[key]=b=MakeSprite(scale,hit.Amount,hit.Critical);
                stack.TryGetValue(hit.Id,out int prev);
                int lift=Math.Max(prev,(int)((now-hit.At)*52*scale/Life));
                stack[hit.Id]=lift+b.Height;
                Point pt=new(head.Value.X-b.Width/2,head.Value.Y-(int)(29*scale)-lift-b.Height);
                var rect=Rectangle.Intersect(area,new Rectangle(pt,b.Size));
                if(rect.Width<=0||rect.Height<=0)continue;
                region=frame.Count==0?rect:Rectangle.Union(region,rect);frame.Add((b,pt));
            }
            if(frame.Count==0){Hide();return;}
            var pos=region.Location;var size=region.Size;
            if(size.Width>7680||size.Height>4320||!ClientToScreen(win,ref pos)){Dispose();return;}
            Ensure(size);
            var g=graphics!;
            g.CompositingMode=CompositingMode.SourceCopy;
            g.FillRectangle(Brushes.Transparent,0,0,size.Width,size.Height);
            g.CompositingMode=CompositingMode.SourceOver;
            foreach(var (b,p) in frame)g.DrawImageUnscaled(b,p.X-region.X,p.Y-region.Y);
            g.Flush(FlushIntention.Sync);
            Point zero=Point.Empty;uint blend=0x01ff0000;
            if(!Visible)Bounds=new Rectangle(pos,size);
            if(!UpdateLayeredWindow(Handle,IntPtr.Zero,ref pos,ref size,dc,ref zero,0,ref blend,2)){Dispose();return;}
            if(!Visible)Show();
        }catch(Exception){Dispose();}
    }
    protected override void Dispose(bool disposing){
        if(disposing){timer.Dispose();sessions.Remove(process);Release();ClearSprites();}
        base.Dispose(disposing);
    }
}


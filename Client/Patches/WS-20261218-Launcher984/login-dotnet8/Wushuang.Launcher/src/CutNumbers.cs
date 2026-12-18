using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
namespace Wushuang.Launcher;

// A small input-transparent animation for each distinct victim, scoped to the foreground game.
// Use only the foreground game of the session that produced this hit.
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
    static readonly Dictionary<(int pid,uint id),CutNumbers> targets=new();
    readonly uint victim;
    int dx,dy,axis;
    static int pending;
    readonly int process;
    readonly System.Windows.Forms.Timer timer=new(){Interval=25};
    readonly List<(long start,int amount,bool critical)> hits=new();

    protected override bool ShowWithoutActivation=>true;
    protected override CreateParams CreateParams {
        get {var p=base.CreateParams;p.ExStyle|=0x080800A0;return p;}
    }
    CutNumbers(int pid,uint id){
        victim=id;
        process=pid;
        FormBorderStyle=FormBorderStyle.None;
        AutoScaleMode=AutoScaleMode.None;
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
        if(id!=0 && (id>>28>1||(amount>0&&!critical&&id>>28!=1) || !Foreground(pid,out _)))return;
        if(Interlocked.Increment(ref pending)>64){Interlocked.Decrement(ref pending);return;}
        long now=Environment.TickCount64;
        try {
            ui.Post(state=>{
                Interlocked.Decrement(ref pending);
                CutNumbers? item=null;
                try{
                    if(id==0){
                        foreach(var f in targets.Values.Where(t=>t.process==pid).ToArray())f.Dispose();
                        return;
                    }
                    if(Environment.TickCount64-now>220||!Foreground(pid,out _))return;
                    if(!targets.TryGetValue((pid,id),out item)){
                        if(amount==0||targets.Count>=20)return;
                        item=new CutNumbers(pid,id);targets.Add((pid,id),item);
                    }
                    item.dx=x;item.dy=y;item.axis=axis;
                    if(amount==0)return;
                    // Prevent two successive impacts from covering one another.
                    item.hits.RemoveAll(h=>now-h.start>=880);
                    if(item.hits.Count>=4)item.hits.RemoveAt(0);
                    item.hits.Add((now,amount,critical));
                    item.Render();
                }catch(Exception){item?.Dispose();}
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
    void Render(){
        try{
            long now=Environment.TickCount64;
            hits.RemoveAll(x=>now-x.start>=880);
            if(hits.Count==0||!Foreground(process,out var win)||!GetClientRect(win,out var area)||
                area.Width<480||area.Height<320){Dispose();return;}
            var head=Project(area.Size,dx,dy,axis);
            if(head==null){Dispose();return;}
            float scale=Math.Clamp(GetDpiForWindow(win)/96f,1,2);
            bool wide=hits.Any(h=>h.critical);
            var size=new Size((int)((wide?310:160)*scale),(int)((wide?211:178)*scale));
            // Float above the nameplate. At the viewport edges clip to the game.
            var pos=new Point(head.Value.X-size.Width/2,head.Value.Y-size.Height-(int)(29*scale));
            var clip=new Rectangle(-pos.X,-pos.Y,area.Width,area.Height);
            if(!ClientToScreen(win,ref pos)){Dispose();return;}
            using var bmp=new Bitmap(size.Width,size.Height,PixelFormat.Format32bppPArgb);
            using(var g=Graphics.FromImage(bmp)){
                g.Clear(Color.Transparent);
                g.SetClip(clip);
                float previous=0;
                for(int i=hits.Count-1;i>=0;--i){
                    var h=hits[i];float age=(now-h.start)/880f;
                    float lift=Math.Max(52*age,previous);
                    var rect=Draw(g,scale,h.amount,h.critical,age,size.Width/2f,size.Height-(lift+5)*scale);
                    previous=lift+rect.Height/scale+9;
                }
            }
            var dc=CreateCompatibleDC(IntPtr.Zero);
            if(dc==IntPtr.Zero){Dispose();return;}
            IntPtr image=IntPtr.Zero,prior=IntPtr.Zero;
            try{
                image=bmp.GetHbitmap(Color.FromArgb(0));
                prior=SelectObject(dc,image);
                Point zero=Point.Empty;uint blend=0x01ff0000;
                if(!Visible)Bounds=new Rectangle(pos,size);
                if(!UpdateLayeredWindow(Handle,IntPtr.Zero,ref pos,ref size,dc,ref zero,0,ref blend,2)){
                    Dispose();return;
                }
                if(!Visible)Show();
                timer.Start();
            }finally{
                if(prior!=IntPtr.Zero)SelectObject(dc,prior);
                if(image!=IntPtr.Zero)DeleteObject(image);
                DeleteDC(dc);
            }
        }catch(Exception){Dispose();}
    }
    protected override void Dispose(bool disposing){
        if(disposing){timer.Dispose();targets.Remove((process,victim));}
        base.Dispose(disposing);
    }
}


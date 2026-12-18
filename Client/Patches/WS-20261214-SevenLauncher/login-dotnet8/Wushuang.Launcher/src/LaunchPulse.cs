using System.Diagnostics;
using System.Drawing.Drawing2D;
using System.Runtime.InteropServices;
using System.Text;

namespace Wushuang.Launcher;

// One HUD per start. No global window search by title or shared progress file.
internal sealed class LaunchPulse : Form
{
    readonly Form launcher;
    readonly Func<string> stage;
    readonly System.Windows.Forms.Timer clock = new() { Interval=33 };
    readonly Stopwatch elapsed=Stopwatch.StartNew();
    long nextScan, tail;
    int pid;
    string? folder;
    long sceneAt=-1, attachedAt;
    bool paused, seenLogo, inScene;
    IntPtr logo;
    public bool Attached => folder != null;
    sealed class OwnerHandle(IntPtr h) : IWin32Window { public IntPtr Handle => h; }
    [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h,out int id);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern IntPtr FindWindowEx(IntPtr parent,IntPtr after,string cls,string? title);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h,out Box r);
    [StructLayout(LayoutKind.Sequential)] struct Box { public int X,Y,R,B; }
    protected override bool ShowWithoutActivation => true;
    protected override CreateParams CreateParams {
        get {var cp=base.CreateParams;cp.ExStyle|=0x08000000|0x80|0x20;return cp;}
    }
    protected override void WndProc(ref Message m) {
        if(m.Msg==0x84){m.Result=(IntPtr)(-1);return;}
        base.WndProc(ref m);
    }
    public LaunchPulse(Form owner,Func<string> status) {
        launcher=owner;stage=status;
        FormBorderStyle=FormBorderStyle.None;StartPosition=FormStartPosition.Manual;
        AutoScaleMode=AutoScaleMode.None;ShowInTaskbar=false;DoubleBuffered=true;
        BackColor=Color.FromArgb(5,14,26);
        clock.Tick+=Tick;clock.Start();
    }
    public bool LogoSeen => seenLogo;
    public void Pause(bool hold){
        paused=hold;
        if(hold){Hide();elapsed.Stop();}
        else {elapsed.Start();Tick(null,EventArgs.Empty);}
    }
    public void Attach(string output,Task finished){
        folder=output;attachedAt=elapsed.ElapsedMilliseconds;
        _=Watch(finished);
    }
    async Task Watch(Task finished){
        try{await finished;}catch(Exception){ /* Existing monitor handles exit status. */ }
        if(!IsDisposed)Dispose();
    }
    protected override void Dispose(bool disposing) {
        if(disposing&&!IsDisposed){clock.Stop();clock.Dispose();}
        base.Dispose(disposing);
    }
    void Center(Rectangle area){
        float scale=Math.Min(launcher.DeviceDpi/96f,Math.Min(area.Width/576f,area.Height/232f));
        int w=(int)(540*scale),h=(int)(202*scale);
        if(w<1||h<1)return;
        var b=new Rectangle(area.X+(area.Width-w)/2,area.Y+(area.Height-h)/2,w,h);
        if(Bounds!=b)Bounds=b;
    }
    Size card;
    void PositionScene(Rectangle viewport){
        float scale=Math.Min(launcher.DeviceDpi/96f,Math.Min(viewport.Width/576f,(viewport.Height-72)/216f));
        if(scale<=0)return;
        int w=(int)(540*scale),h=(int)(202*scale);
        int top=Math.Max(0,Math.Min((viewport.Height-h)/2,viewport.Height-72-h));
        var bounds=new Rectangle(viewport.Left+(viewport.Width-w)/2,viewport.Top+top,w,viewport.Height-top);
        if(card!=new Size(w,h)||Size!=bounds.Size){
            card=new Size(w,h);
            var shape=new Region(new Rectangle(Point.Empty,card));
            shape.Union(new Rectangle(0,bounds.Height-72,w,72));
            Region=shape;
        }
        if(Bounds!=bounds)Bounds=bounds;
    }
    void ReadPhase(){
        if(folder==null)return;
        try{
            if(pid==0){
                var file=Path.Combine(folder,"owned-client.pid");
                if(!File.Exists(file)||!int.TryParse(File.ReadAllText(file),out pid)||pid<=0){pid=0;return;}
            }
            if(logo==IntPtr.Zero){
                IntPtr h=IntPtr.Zero;
                for(int i=0;i<12;i++){
                    h=FindWindowEx(IntPtr.Zero,h,"CQYH.OwnedLogo.CpuPresent.v2",null);
                    if(h==IntPtr.Zero)break;
                    GetWindowThreadProcessId(h,out int owner);
                    if(owner==pid){logo=h;break;}
                }
            }
            if(sceneAt>=0)return;
            var path=Path.Combine(folder,"socket-"+pid+".log");
            if(!File.Exists(path))return;
            using var stream=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.ReadWrite|FileShare.Delete);
            if(stream.Length<=tail)return;
            stream.Position=Math.Max(0,tail-96);
            Span<byte> data=stackalloc byte[8192];
            int n=stream.Read(data);tail=stream.Position;
            if(data[..n].IndexOf("all92 frames painted; visible cadence completed; loading handoff started"u8)>=0)
                sceneAt=elapsed.ElapsedMilliseconds;
        }catch(IOException){}catch(UnauthorizedAccessException){}
    }
    void Tick(object? sender,EventArgs args){
        if(IsDisposed||paused)return;
        if(launcher.IsDisposed||launcher.Disposing){Dispose();return;}
        long now=elapsed.ElapsedMilliseconds;
        if(Attached && (now-attachedAt>155000 || (sceneAt>=0&&now-sceneAt>61000))){Dispose();return;}
        if(now>=nextScan){nextScan=now+100;ReadPhase();}
        if(logo!=IntPtr.Zero){
            GetWindowThreadProcessId(logo,out int owner);
            if(owner!=pid){Dispose();return;}
            if(!seenLogo && IsWindowVisible(logo)){
                seenLogo=true;Hide();Owner=null;
                if(launcher.WindowState!=FormWindowState.Minimized)launcher.WindowState=FormWindowState.Minimized;
            }
        }
        if(seenLogo || sceneAt>=0){
            if(!inScene && Visible)Hide();
            GetWindowThreadProcessId(GetForegroundWindow(),out int active);
            if(sceneAt<0||active!=pid||!IsWindowVisible(logo)||!GetWindowRect(logo,out var box)){
                if(Visible)Hide();return;
            }
            PositionScene(Rectangle.FromLTRB(box.X,box.Y,box.R,box.B));
            if(!Visible){
                inScene=true;TopMost=true;
                try{Show(new OwnerHandle(logo));}catch(InvalidOperationException){Dispose();return;}
            }
        }else{
            if(Attached&&now-attachedAt>92000){Hide();return;}
            if(launcher.WindowState==FormWindowState.Minimized||!launcher.Visible||!launcher.Enabled){
                if(Visible)Hide();return;
            }
            Center(launcher.RectangleToScreen(launcher.ClientRectangle));
            if(!Visible)Show(launcher);
        }
        Invalidate();
    }
    protected override void OnPaint(PaintEventArgs e){
        var now=elapsed.ElapsedMilliseconds;
        if(inScene)e.Graphics.FillRectangle(Brushes.Black,0,ClientSize.Height-72,ClientSize.Width,72);
        Draw(e.Graphics,inScene?card:ClientSize,inScene,stage(),(now-(inScene?sceneAt:0))/1000d);
    }
    internal static void Draw(Graphics g,Size size,bool scene,string phase,double t){
        g.ScaleTransform(size.Width/540f,size.Height/202f);
        g.SmoothingMode=SmoothingMode.AntiAlias;
        g.TextRenderingHint=System.Drawing.Text.TextRenderingHint.AntiAliasGridFit;
        var ice=Color.FromArgb(99,236,255);var gold=Color.FromArgb(255,199,103);
        var accent=scene?gold:ice;var secondary=scene?ice:gold;
        using var bg=new LinearGradientBrush(new Rectangle(0,0,540,202),Color.FromArgb(10,32,54),Color.FromArgb(3,10,23),27f);
        g.FillRectangle(bg,0,0,540,202);
        using var grid=new Pen(Color.FromArgb(15,ice));
        for(int x=-200;x<550;x+=25)g.DrawLine(grid,x,202,x+202,0);
        for(int y=0;y<202;y+=25)g.DrawLine(grid,0,y,540,y);
        using var rim=new Pen(Color.FromArgb(116,ice));
        using var bright=new Pen(accent,2f);
        using var amber=new Pen(secondary,1.5f);
        g.DrawRectangle(rim,1,1,538,200);
        foreach(int sign in new[]{-1,1}){
            var edge=g.Save();g.TranslateTransform(sign<0?539:1,1);g.ScaleTransform(sign,1);
            g.DrawLines(bright,new Point[]{new(0,36),new(0,12),new(12,0),new(68,0)});
            g.DrawLines(bright,new Point[]{new(0,177),new(0,187),new(13,199),new(42,199)});
            for(int i=0;i<4;i++)g.DrawLine(amber,77+i*6,2,73+i*6,7);
            g.Restore(edge);
        }
        var save=g.Save();g.TranslateTransform(101,101);
        using var glowShape=new GraphicsPath();glowShape.AddEllipse(-96,-96,192,192);
        using var glow=new PathGradientBrush(glowShape){CenterColor=Color.FromArgb(98,accent),SurroundColors=[Color.FromArgb(0,accent)]};
        g.FillPath(glow,glowShape);
        g.DrawEllipse(rim,-73,-73,146,146);
        for(int i=0;i<60;i++){
            g.DrawLine(i%5==0?amber:rim,0,-69,0,i%5==0?-62:-66);
            g.RotateTransform(6);
        }
        for(int i=0;i<3;i++){
            g.DrawArc(bright,-58,-58,116,116,(float)(t*61+i*120),78);
            g.DrawArc(amber,-49,-49,98,98,(float)(-t*42+i*120),39);
        }
        g.DrawPolygon(rim,new Point[]{new(0,-42),new(37,-21),new(37,21),new(0,42),new(-37,21),new(-37,-21)});
        using var jewel=new LinearGradientBrush(new Rectangle(-24,-34,48,68),Color.White,accent,72f);
        g.FillPolygon(jewel,new Point[]{new(0,-33),new(10,-5),new(28,-15),new(0,30),new(5,3),new(-8,7)});
        g.FillPolygon(jewel,new Point[]{new(-28,-15),new(-11,-6),new(-4,25)});
        g.Restore(save);
        void Label(string s,float x,float y,float px,Color c,bool bold=false,string family="Microsoft YaHei UI"){
            using var font=new Font(family,px,bold?FontStyle.Bold:FontStyle.Regular,GraphicsUnit.Pixel);
            using var brush=new SolidBrush(c);g.DrawString(s,font,brush,x,y,StringFormat.GenericTypographic);
        }
        Label(scene?"SCENE   /   02":"LAUNCH   /   01",200,29,14,accent,true,"Consolas");
        Label(TimeSpan.FromSeconds(t).ToString(@"mm\:ss"),448,26,20,secondary,true,"Consolas");
        Label(scene?"游戏场景加载中...":phase,198,58,25,Color.FromArgb(235,249,255),true);
        for(int i=0;i<50;i++){
            double d=(i-t*18+60000)%60;
            double k=Math.Exp(-Math.Pow((d-6)/4.3,2));
            using var brush=new SolidBrush(Color.FromArgb(55+(int)(200*k),accent));
            g.FillRectangle(brush,202+i*6,111,4,9);
        }
        g.DrawLine(rim,202,128,500,128);
        Label(scene?"按 Esc 可以跳过":"启动中，请勿重复点击",201,146,15,Color.FromArgb(171,203,223));
        for(int i=0;i<3;i++){
            using var p=new Pen(Color.FromArgb(85+(int)(160*(.5+.5*Math.Cos(5*t-i))),accent),2);
            int x=474+i*10;g.DrawLines(p,new Point[]{new(x,149),new(x+5,155),new(x,161)});
        }
    }
}

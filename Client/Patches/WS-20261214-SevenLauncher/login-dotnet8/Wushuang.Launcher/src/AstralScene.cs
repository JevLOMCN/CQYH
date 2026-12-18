using System.Drawing.Drawing2D;
using System.Drawing.Imaging;

namespace Wushuang.Launcher;

internal sealed class AstralScene : IDisposable
{
    readonly Bitmap sky = new(1236,650,PixelFormat.Format32bppPArgb);
    static readonly Color ice = Color.FromArgb(95,228,255), gold = Color.FromArgb(255,197,103);
    const float X=170, Y=293;
    static void Glow(Graphics g,float x,float y,float w,float h,Color c)
    {
        using var shape=new GraphicsPath();
        shape.AddEllipse(x-w,y-h,2*w,2*h);
        using var fill=new PathGradientBrush(shape){CenterColor=c,SurroundColors=[Color.FromArgb(0,c)]};
        g.FillPath(fill,shape);
    }
    static PointF Orbit(float radius,double t) => new(X+radius*(float)Math.Cos(t), Y+radius*(float)Math.Sin(t));
    static void Facet(Graphics g,int rgb,params PointF[] pts)
    {
        using var brush=new SolidBrush(Color.FromArgb(255,Color.FromArgb(rgb)));
        g.FillPolygon(brush,pts);
    }
    public AstralScene()
    {
        using var g=Graphics.FromImage(sky);
        g.SmoothingMode=SmoothingMode.AntiAlias;
        g.Clear(Color.FromArgb(5,11,24));
        Glow(g,296,260,570,510,Color.FromArgb(36,72,129));
        Glow(g,1010,0,530,230,Color.FromArgb(17,53,84));
        Glow(g,X,Y,212,322,Color.FromArgb(18,125,169));
        Glow(g,X,Y,125,126,Color.FromArgb(8,25,60));
        var rand=new Random(718);
        for(int i=0;i<2360;i++)
        {
            int x=rand.Next(1236),y=rand.Next(650);
            using var dot=new SolidBrush(Color.FromArgb(rand.Next(22,160),i%9==0?gold:ice));
            g.FillRectangle(dot,x,y,1,1);
        }
        using var wire=new Pen(Color.FromArgb(55,ice));
        for(int i=0;i<16;i++)
        {
            int x=365+i*62;
            g.DrawLines(wire,new Point[]{new(x,0),new(x+32,32),new(x+64,32),new(x+69,37)});
            g.DrawEllipse(wire,x+68,36,3,3);
        }
        foreach(int r in new[]{86,94,111,138,143,166,192,259,265})
            g.DrawEllipse(wire,X-r,Y-r,2*r,2*r);
        using var brass=new Pen(Color.FromArgb(199,gold),1.2f);
        using var blue=new Pen(Color.FromArgb(182,ice),1.4f);
        for(int i=0;i<120;i++)
        {
            var a=i*Math.PI/60;
            g.DrawLine(i%5==0?brass:wire,Orbit(143,a),Orbit(i%10==0?158:i%5==0?151:147,a));
            if(i%10==0)
            {
                g.DrawArc(brass,X-134,Y-134,268,268,i*3+3,23);
                g.DrawLine(wire,Orbit(138,a),Orbit(138,a+Math.PI*2/3));
                g.DrawLine(wire,Orbit(166,a),Orbit(192,a));
                var point=Orbit(134,a);
                g.DrawEllipse(brass,point.X-2,point.Y-2,4,4);
            }
        }
        for(int j=0;j<4;j++)
        {
            var pts=new List<PointF>{new(0,650)};
            for(int i=0;i<=350;i+=7)
                pts.Add(new(i,456+j*42+56*(float)Math.Sin(i*.022+j*.4)-rand.Next(35)));
            pts.Add(new(350,650));
            Facet(g,new[]{0x153356,0x0f2747,0x091b35,0x060f22}[j],pts.ToArray());
        }
        Glow(g,X,515,159,84,Color.FromArgb(145,27,157,214));
        for(int i=0;i<6;i++)
            g.DrawEllipse(i==2?blue:wire, X-34-i*18,511-i*4,68+i*36,16+i*8);
        Glow(g,X,Y,59,244,Color.FromArgb(189,72,209,255));
        // Faceted suspended blade and symmetrical gilded hilt.
        for(int side=-1;side<=1;side+=2)
        {
            PointF P(int x,int y)=>new(X+x*side,y);
            Facet(g,side<0?0x3c91b6:0x123360,P(0,218),P(32,202),P(22,359),P(0,505));
            Facet(g,side<0?0xcafaff:0x64c4ea,P(32,202),P(22,359),P(0,505),P(13,349));
            Facet(g,side<0?0x61dffd:0x217cbe,P(0,255),P(12,232),P(0,480));
            Facet(g,0x805026,P(0,244),P(87,170),P(67,214));
            Facet(g,0xffdb89,P(0,229),P(99,159),P(53,203));
            Facet(g,0xba772a,P(0,237),P(55,202),P(22,210),P(0,184));
            Facet(g,0xffedb2,P(0,207),P(0,119),P(10,153),P(6,195));
            Facet(g,0x164670,P(0,196),P(0,132),P(6,155));
            Facet(g,0xffcc69,P(0,166),P(17,216),P(0,246));
            Facet(g,side<0?0xedffff:0x2099d4,P(0,178),P(12,215),P(0,235));
            Facet(g,0xc38943,P(0,81),P(12,112),P(0,136));
            Facet(g,side<0?0xfcfbce:0x87d7ef,P(0,91),P(8,112),P(0,126));
        }
        g.DrawLine(Pens.White,X,246,X,491);
        Glow(g,X,215,60,10,Color.White);
        Glow(g,X,510,88,6,ice);
        using var title=new Font("Microsoft YaHei UI",15,FontStyle.Bold);
        TextRenderer.DrawText(g,"七 职 业   ·   无 双",title,new Rectangle(5,567,330,39),gold,TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter);
        g.DrawLine(brass,123,614,217,614);
        g.DrawRectangle(wire,0,0,1235,649);
        g.DrawLine(brass,342,109,1207,109);
    }

    public void Paint(Graphics g,Size size,double time)
    {
        var state=g.Save();
        g.ScaleTransform(size.Width/1236f,size.Height/650f);
        g.DrawImage(sky,new Rectangle(0,0,1236,650));
        g.SmoothingMode=SmoothingMode.AntiAlias;
        g.SetClip(new Rectangle(1,1,336,648),CombineMode.Intersect);
        for(int i=0;i<3;i++)
        {
            float r=100+i*26;
            double a=time*(i==1?-.38:.44)+i*2.04;
            Color c=i==1?gold:ice;
            for(int k=0;k<14;k++)
            {
                using var pen=new Pen(Color.FromArgb(226-15*k,c),2.2f-k*.09f);
                g.DrawArc(pen,X-r,Y-r,2*r,2*r,(float)(a*180/Math.PI)-4*(k+1),4.4f);
            }
            var p=Orbit(r,a);
            Glow(g,p.X,p.Y,11,11,c);
            g.FillEllipse(Brushes.White,p.X-2,p.Y-2,4,4);
        }
        // Flowing filaments curve around the blade. Fade at the edges of the artwork.
        using var light = new LinearGradientBrush(new Point(0,0),new Point(336,0),Color.Transparent,ice);
        light.InterpolationColors = new ColorBlend {
            Colors=[Color.Transparent,Color.FromArgb(82,ice),Color.FromArgb(12,ice),Color.FromArgb(67,ice),Color.Transparent],
            Positions=[0,.19f,.5f,.83f,1] };
        for(int i=0;i<9;i++)
        {
            float shift = (float)Math.Sin(time*.64+i*.11)*31;
            using var line = new Pen(light,i==0?1.6f:.55f);
            g.DrawBezier(line,0,368+i*3+shift,99,475-shift,238,260+i*9+shift,336,376-shift);
        }
        for(int i=0;i<48;i++)
        {
            float x=14+i*79%305+8*(float)Math.Sin(time*.65+i);
            double k=(time*(.045+.007*(i%9))+i*.618)%1;
            float y=540-(float)k*478;
            using var spark=new Pen(Color.FromArgb((int)(200*Math.Sin(k*Math.PI)),i%3==0?gold:ice),1.6f);
            g.DrawLine(spark,x,y,x+.8f,y+2+i%4);
        }
        float wave=(float)(time%4)/4;
        Glow(g,X,245+wave*254,34,7,Color.FromArgb((int)(230*Math.Sin(wave*Math.PI)),Color.White));
        Glow(g,X,214,63+18*(float)Math.Sin(time*1.8),19,Color.FromArgb(132,ice));
        g.Restore(state);
        var header=g.Save();
        g.ScaleTransform(size.Width/1236f,size.Height/650f);
        g.SetClip(new Rectangle(343,101,865,12),CombineMode.Intersect);
        float head = 285+990*(float)((time%7)/7);
        Glow(g,head,109,58,4,Color.FromArgb(235,gold));
        Glow(g,head,109,11,3,Color.White);
        g.Restore(header);
    }
    public void Dispose()=>sky.Dispose();
}

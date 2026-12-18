using System.ComponentModel;
using System.Drawing.Drawing2D;

namespace Wushuang.Launcher;

public enum PrimaryButtonAction { EnterGame, Update, CancelUpdate }
public enum WindowButtonGlyph { None, Minimize, Close, Settings }

public sealed class SkinButton : Button
{
    private bool _hover;
    private WindowButtonGlyph _glyph;

    [DefaultValue(false)]
    public bool Primary { get; set; }

    [DefaultValue(PrimaryButtonAction.EnterGame)]
    public PrimaryButtonAction PrimaryAction { get; set; }

    [DefaultValue(WindowButtonGlyph.None)]
    public WindowButtonGlyph WindowGlyph
    {
        get => _glyph;
        set
        {
            _glyph = value;
            SetStyle(ControlStyles.Opaque, value != WindowButtonGlyph.None);
            if (value != WindowButtonGlyph.None)
            {
                UseVisualStyleBackColor = false;
                BackColor = UiTheme.Panel;
                FlatAppearance.MouseOverBackColor = UiTheme.Panel;
                FlatAppearance.MouseDownBackColor = UiTheme.Panel;
            }
            Invalidate();
        }
    }

    public SkinButton()
    {
        SetStyle(ControlStyles.UserPaint | ControlStyles.SupportsTransparentBackColor | ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer, true);
        FlatStyle = FlatStyle.Flat;
        FlatAppearance.BorderSize = 0;
        BackColor = Color.Transparent;
        Cursor = Cursors.Hand;
        ForeColor = UiTheme.Accent;
        Font = new Font(UiTheme.FontName, 10f);
    }

    protected override void OnMouseEnter(EventArgs e) { _hover = true; Invalidate(); base.OnMouseEnter(e); }
    protected override void OnMouseLeave(EventArgs e) { _hover = false; Invalidate(); base.OnMouseLeave(e); }
    protected override void OnPaintBackground(PaintEventArgs e)
    {
        if (WindowGlyph == WindowButtonGlyph.None)
            base.OnPaintBackground(e);
    }

    protected override void OnPaint(PaintEventArgs e)
    {
        if (Primary)
        {
            var y = PrimaryAction switch
            {
                PrimaryButtonAction.Update => 95,
                PrimaryButtonAction.CancelUpdate => 178,
                _ => 12
            };
            var src = new Rectangle((_hover && Enabled) ? 303 : 12, y, 287, 59);
            e.Graphics.DrawImage(UiTheme.Asset("icon.png"), ClientRectangle, src, GraphicsUnit.Pixel);
            if (!Enabled)
            {
                using var brush = new SolidBrush(Color.FromArgb(110, UiTheme.Panel));
                e.Graphics.FillRectangle(brush, ClientRectangle);
            }
        }
        else if (WindowGlyph != WindowButtonGlyph.None)
        {
            PaintWindowBackground(e.Graphics);
            PaintGlyph(e.Graphics);
            return;
        }
        else
        {
            using var fill = new SolidBrush((_hover && Enabled) ? Color.FromArgb(25, 65, 88) : UiTheme.Panel);
            e.Graphics.FillRectangle(fill, ClientRectangle);
            using var pen = new Pen((_hover && Enabled) ? UiTheme.Accent : UiTheme.Border);
            e.Graphics.DrawRectangle(pen, 0, 0, Width - 1, Height - 1);
            TextRenderer.DrawText(e.Graphics, Text, Font, ClientRectangle, Enabled ? UiTheme.Accent : UiTheme.Muted,
                TextFormatFlags.EndEllipsis | TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter);
        }

        if (Focused && ShowFocusCues)
            ControlPaint.DrawFocusRectangle(e.Graphics, Rectangle.Inflate(ClientRectangle, -4, -4), UiTheme.Accent, BackColor);
    }

    private void PaintWindowBackground(Graphics g)
    {
        using var brush = new SolidBrush(Parent?.BackColor ?? UiTheme.Panel);
        g.FillRectangle(brush, ClientRectangle);
    }

    private void PaintGlyph(Graphics g)
    {
        var state = g.Save();
        try
        {
            var scale = Math.Min(Width, Height) / 36f;
            g.TranslateTransform((Width - 36f * scale) / 2f, (Height - 36f * scale) / 2f);
            g.ScaleTransform(scale, scale);
            g.SmoothingMode = SmoothingMode.AntiAlias;
            using var pen = new Pen(!Enabled ? UiTheme.Muted : (_hover ? UiTheme.Accent : UiTheme.Text), 1.8f)
            {
                StartCap = LineCap.Round,
                EndCap = LineCap.Round
            };
            g.DrawEllipse(pen, 2.2f, 2.2f, 31.6f, 31.6f);
            switch (WindowGlyph)
            {
                case WindowButtonGlyph.Minimize:
                    g.DrawLine(pen, 11.5f, 18f, 24.5f, 18f);
                    break;
                case WindowButtonGlyph.Close:
                    g.DrawLine(pen, 13f, 13f, 23f, 23f);
                    g.DrawLine(pen, 23f, 13f, 13f, 23f);
                    break;
                default:
                    g.DrawEllipse(pen, 12.5f, 12.5f, 11f, 11f);
                    g.DrawEllipse(pen, 16.2f, 16.2f, 3.6f, 3.6f);
                    for (var i = 0; i < 8; i++)
                    {
                        var a = i * Math.PI / 4.0;
                        g.DrawLine(pen,
                            18f + 6f * (float)Math.Cos(a), 18f + 6f * (float)Math.Sin(a),
                            18f + 8.4f * (float)Math.Cos(a), 18f + 8.4f * (float)Math.Sin(a));
                    }
                    break;
            }
        }
        finally { g.Restore(state); }
    }
}

public sealed class SkinCard : Panel
{
    public SkinCard()
    {
        DoubleBuffered = true;
        BackColor = UiTheme.Panel;
    }

    protected override void OnPaint(PaintEventArgs e)
    {
        base.OnPaint(e);
        using var border = new Pen(UiTheme.Border);
        e.Graphics.DrawRectangle(border, 0, 0, Width - 1, Height - 1);
        using var accent = new Pen(UiTheme.Accent, 2f);
        e.Graphics.DrawLine(accent, 28, 0, 110, 0);
    }
}

public sealed class SkinProgressBar : Control
{
    private int _value;

    [DefaultValue(0)]
    public int Value
    {
        get => _value;
        set { _value = Math.Clamp(value, 0, 100); Invalidate(); }
    }

    public SkinProgressBar()
    {
        SetStyle(ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer, true);
        BackColor = UiTheme.Panel;
        Size = new Size(466, 20);
    }

    protected override void OnPaint(PaintEventArgs e)
    {
        base.OnPaint(e);
        var bar = new Rectangle(0, Height/4, Width-1, Math.Max(3,Height/2));
        using var frame=new Pen(UiTheme.Border);
        e.Graphics.DrawRectangle(frame,bar);
        bar.Inflate(-2,-2);
        if (_value>0 && bar.Width>0 && bar.Height>0)
        {
            using var fill=new LinearGradientBrush(bar,Color.FromArgb(38,152,209),Color.FromArgb(130,241,255),0f);
            e.Graphics.FillRectangle(fill,bar.X,bar.Y,Math.Max(1,bar.Width*_value/100),bar.Height);
        }
    }
}

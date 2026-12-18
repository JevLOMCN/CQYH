using System.Drawing.Drawing2D;
using CqyhConsole.Core;

namespace CqyhConsole.Ui;

public static class Theme
{
    public static readonly Color Ink = Color.FromArgb(0x1c, 0x19, 0x15);
    public static readonly Color Muted = Color.FromArgb(0x6d, 0x66, 0x5c);
    public static readonly Color Line = Color.FromArgb(0xd9, 0xd1, 0xc3);
    public static readonly Color Paper = Color.FromArgb(0xf6, 0xf2, 0xea);
    public static readonly Color Paper2 = Color.FromArgb(0xff, 0xfd, 0xf8);
    public static readonly Color Back = Color.FromArgb(0xe4, 0xdd, 0xd1);
    public static readonly Color Side = Color.FromArgb(0x24, 0x1f, 0x1b);
    public static readonly Color Side2 = Color.FromArgb(0x31, 0x2b, 0x26);
    public static readonly Color SideText = Color.FromArgb(0xf3, 0xec, 0xdf);
    public static readonly Color SideMuted = Color.FromArgb(0xc8, 0xbf, 0xb3);
    public static readonly Color NavBack = Color.FromArgb(0xef, 0xe8, 0xdc);
    public static readonly Color Ready = Color.FromArgb(0x1d, 0x6b, 0x43);
    public static readonly Color Wait = Color.FromArgb(0x8a, 0x5a, 0x12);
    public static readonly Color Down = Color.FromArgb(0x8a, 0x83, 0x7a);
    public static readonly Color Bad = Color.FromArgb(0x8d, 0x2a, 0x2a);
    public static readonly Color Run = Color.FromArgb(0x6e, 0x1d, 0x22);
    public static readonly Color Stop = Color.FromArgb(0x3c, 0x34, 0x2c);
    public static readonly Color WaitBanner = Color.FromArgb(0x7a, 0x4e, 0x10);
    public static readonly Color Shared = Color.FromArgb(0x1d, 0x4d, 0x45);
    public static readonly Color Go = Color.FromArgb(0xd8, 0xf0, 0xd4);
    public static readonly Color GoOn = Color.FromArgb(0xb7, 0xe3, 0xb0);
    public static readonly Color WarnBack = Color.FromArgb(0xff, 0xf6, 0xe8);
    public static readonly Color WarnLine = Color.FromArgb(0xe4, 0xc4, 0x8a);
    public static readonly Color WarnText = Color.FromArgb(0x6a, 0x4a, 0x12);
    public static readonly Color LogBack = Color.FromArgb(0x1a, 0x17, 0x14);
    public static readonly Color LogText = Color.FromArgb(0xef, 0xe7, 0xda);
    public static readonly Color Mine = Color.FromArgb(0xe5, 0xf3, 0xdf);

    public static readonly Font Body = new("Microsoft YaHei UI", 9.75f);
    public static readonly Font Bold = new("Microsoft YaHei UI", 9.75f, FontStyle.Bold);
    public static readonly Font Small = new("Microsoft YaHei UI", 9f);
    public static readonly Font H3 = new("Microsoft YaHei UI", 10.5f, FontStyle.Bold);
    public static readonly Font BannerName = new("Microsoft YaHei UI", 20f, FontStyle.Bold);
    public static readonly Font BannerEntry = new("Microsoft YaHei UI", 13f, FontStyle.Bold);
    public static readonly Font Mono = new("Consolas", 9.75f);

    public static Color PhaseColor(ZonePhase phase) => phase switch
    {
        ZonePhase.Run => Run,
        ZonePhase.Wait => WaitBanner,
        ZonePhase.Bad => Bad,
        _ => Stop,
    };

    public static string PhaseText(ZonePhase phase) => phase switch
    {
        ZonePhase.Run => "运行中",
        ZonePhase.Wait => "启动中",
        ZonePhase.Bad => "异常",
        _ => "已停止",
    };

    public static (string Text, Color Color) Tag(SvcState state) => state switch
    {
        SvcState.Ready => ("READY", Ready),
        SvcState.Wait => ("启动中", Wait),
        SvcState.Bad => ("已退出", Bad),
        _ => ("已停止", Down),
    };

    public static Button Button(string text, Color back, Color fore, Color? border = null)
    {
        var b = new Button
        {
            Text = text,
            AutoSize = true,
            AutoSizeMode = AutoSizeMode.GrowAndShrink,
            FlatStyle = FlatStyle.Flat,
            BackColor = back,
            ForeColor = fore,
            Font = Body,
            Padding = new Padding(8, 2, 8, 2),
            Margin = new Padding(0, 0, 8, 0),
            Cursor = Cursors.Hand,
        };
        b.FlatAppearance.BorderColor = border ?? back;
        b.FlatAppearance.BorderSize = 1;
        b.EnabledChanged += (_, _) => b.BackColor = b.Enabled ? back : Blend(back, Paper2, 0.55);
        return b;
    }

    public static Button Ok(string text) => Button(text, Ready, Color.White);
    public static Button Danger(string text) => Button(text, Bad, Color.White);
    public static Button Ghost(string text) => Button(text, Color.White, Ink, Color.FromArgb(0xcf, 0xc6, 0xb6));

    public static Label Hint(string text) => new()
    {
        Text = text,
        AutoSize = true,
        ForeColor = Muted,
        Font = Body,
        Margin = new Padding(0, 0, 0, 10),
        MaximumSize = new Size(1100, 0),
    };

    public static Label Warn(string text)
    {
        var l = new Label
        {
            Text = text,
            AutoSize = true,
            ForeColor = WarnText,
            BackColor = WarnBack,
            Font = Body,
            Padding = new Padding(10, 8, 10, 8),
            Margin = new Padding(0, 0, 0, 10),
            MaximumSize = new Size(1100, 0),
        };
        l.Paint += (_, e) => { using var p = new Pen(WarnLine); e.Graphics.DrawRectangle(p, 0, 0, l.Width - 1, l.Height - 1); };
        return l;
    }

    public static Color Blend(Color a, Color b, double t) => Color.FromArgb(
        (int)(a.R + (b.R - a.R) * t), (int)(a.G + (b.G - a.G) * t), (int)(a.B + (b.B - a.B) * t));

    public static void DrawPill(Graphics g, Rectangle bounds, string text, Color color, Font font)
    {
        var size = TextRenderer.MeasureText(text, font);
        int w = Math.Max(56, size.Width + 12), h = size.Height + 2;
        var r = new Rectangle(bounds.X + 6, bounds.Y + (bounds.Height - h) / 2, w, h);
        g.SmoothingMode = SmoothingMode.AntiAlias;
        using (var path = Rounded(r, h / 2))
        using (var brush = new SolidBrush(color))
            g.FillPath(brush, path);
        TextRenderer.DrawText(g, text, font, r, Color.White, TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter);
    }

    public static GraphicsPath Rounded(Rectangle r, int radius)
    {
        var path = new GraphicsPath();
        int d = Math.Max(1, radius * 2);
        path.AddArc(r.X, r.Y, d, d, 180, 90);
        path.AddArc(r.Right - d, r.Y, d, d, 270, 90);
        path.AddArc(r.Right - d, r.Bottom - d, d, d, 0, 90);
        path.AddArc(r.X, r.Bottom - d, d, d, 90, 90);
        path.CloseFigure();
        return path;
    }

    public static DataGridView Grid()
    {
        var grid = new DataGridView
        {
            Dock = DockStyle.Fill,
            ReadOnly = true,
            AllowUserToAddRows = false,
            AllowUserToDeleteRows = false,
            AllowUserToResizeRows = false,
            RowHeadersVisible = false,
            SelectionMode = DataGridViewSelectionMode.FullRowSelect,
            MultiSelect = false,
            BackgroundColor = Paper2,
            BorderStyle = BorderStyle.None,
            CellBorderStyle = DataGridViewCellBorderStyle.SingleHorizontal,
            GridColor = Line,
            EnableHeadersVisualStyles = false,
            ColumnHeadersBorderStyle = DataGridViewHeaderBorderStyle.None,
            ColumnHeadersHeight = 32,
            ColumnHeadersHeightSizeMode = DataGridViewColumnHeadersHeightSizeMode.DisableResizing,
            AutoSizeRowsMode = DataGridViewAutoSizeRowsMode.None,
            Font = Body,
        };
        grid.RowTemplate.Height = 30;
        grid.ColumnHeadersDefaultCellStyle.BackColor = Color.FromArgb(0xf0, 0xeb, 0xe2);
        grid.ColumnHeadersDefaultCellStyle.ForeColor = Color.FromArgb(0x4e, 0x48, 0x3f);
        grid.ColumnHeadersDefaultCellStyle.Font = Bold;
        grid.ColumnHeadersDefaultCellStyle.SelectionBackColor = grid.ColumnHeadersDefaultCellStyle.BackColor;
        grid.DefaultCellStyle.BackColor = Paper2;
        grid.DefaultCellStyle.ForeColor = Ink;
        grid.DefaultCellStyle.SelectionBackColor = Color.FromArgb(0xf1, 0xea, 0xdc);
        grid.DefaultCellStyle.SelectionForeColor = Ink;
        grid.DefaultCellStyle.Padding = new Padding(4, 0, 4, 0);
        return grid;
    }

    public static DataGridViewTextBoxColumn Col(string header, int width, bool fill = false, bool mono = false)
    {
        var c = new DataGridViewTextBoxColumn
        {
            HeaderText = header,
            Width = width,
            SortMode = DataGridViewColumnSortMode.NotSortable,
            AutoSizeMode = fill ? DataGridViewAutoSizeColumnMode.Fill : DataGridViewAutoSizeColumnMode.None,
        };
        if (mono) c.DefaultCellStyle.Font = Mono;
        return c;
    }
}

/// <summary>Rounded paper card with an optional heading.</summary>
public sealed class Card : Panel
{
    public Card()
    {
        BackColor = Theme.Paper2;
        Padding = new Padding(14, 12, 14, 12);
        Margin = new Padding(0, 0, 0, 12);
        DoubleBuffered = true;
    }

    protected override void OnPaint(PaintEventArgs e)
    {
        base.OnPaint(e);
        e.Graphics.SmoothingMode = SmoothingMode.AntiAlias;
        using var path = Theme.Rounded(new Rectangle(0, 0, Width - 1, Height - 1), 8);
        using var pen = new Pen(Theme.Line);
        e.Graphics.DrawPath(pen, path);
    }
}

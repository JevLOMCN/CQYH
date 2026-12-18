using System.Drawing.Drawing2D;
using CqyhConsole.Core;

namespace CqyhConsole.Ui;

public sealed class NavButton : Control
{
    bool selected, hover;

    public NavButton(string text, bool go)
    {
        Text = text;
        Go = go;
        Font = Theme.Body;
        Cursor = Cursors.Hand;
        Margin = new Padding(0, 0, 6, 0);
        SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.UserPaint | ControlStyles.SupportsTransparentBackColor, true);
        BackColor = Color.Transparent;
        Size = new Size(TextRenderer.MeasureText(text, Font).Width + 22, 26);
    }

    public bool Go { get; }
    public string? Hint { get; init; }

    public bool Selected
    {
        get => selected;
        set { selected = value; Invalidate(); }
    }

    protected override void OnMouseEnter(EventArgs e) { hover = true; Invalidate(); base.OnMouseEnter(e); }
    protected override void OnMouseLeave(EventArgs e) { hover = false; Invalidate(); base.OnMouseLeave(e); }
    protected override void OnEnabledChanged(EventArgs e) { Cursor = Enabled ? Cursors.Hand : Cursors.Default; Invalidate(); base.OnEnabledChanged(e); }

    protected override void OnPaint(PaintEventArgs e)
    {
        var g = e.Graphics;
        g.SmoothingMode = SmoothingMode.AntiAlias;
        Color back, fore = Color.FromArgb(0x3d, 0x38, 0x32), border = Color.Transparent;
        if (!Enabled) { back = Color.Transparent; fore = Color.FromArgb(0xb0, 0xa8, 0x9c); }
        else if (Go) { back = selected ? Theme.GoOn : hover ? Color.FromArgb(0xc6, 0xe8, 0xc0) : Theme.Go; border = Color.FromArgb(0xb5, 0xd9, 0xae); if (selected) fore = Color.FromArgb(0x1c, 0x3a, 0x22); }
        else if (selected) { back = Theme.Ink; fore = Theme.Paper; }
        else back = hover ? Color.FromArgb(0xe3, 0xda, 0xcb) : Color.Transparent;
        var r = new Rectangle(0, 0, Width - 1, Height - 1);
        using (var path = Theme.Rounded(r, r.Height / 2))
        {
            if (back.A > 0) { using var b = new SolidBrush(back); g.FillPath(b, path); }
            if (border.A > 0) { using var p = new Pen(border); g.DrawPath(p, path); }
        }
        TextRenderer.DrawText(g, Text, Font, r, fore, TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter);
    }
}

public sealed class ZoneItem : Control
{
    public ZoneItem()
    {
        SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.UserPaint, true);
        Height = 58;
        Cursor = Cursors.Hand;
    }

    public string ZoneName { get; set; } = "";
    public string Detail { get; set; } = "";
    public ZonePhase Phase { get; set; }
    public bool Selected { get; set; } = true;

    protected override void OnPaint(PaintEventArgs e)
    {
        var g = e.Graphics;
        g.SmoothingMode = SmoothingMode.AntiAlias;
        g.Clear(Theme.Side2);
        var r = new Rectangle(0, 0, Width - 1, Height - 1);
        if (Selected)
        {
            using var path = Theme.Rounded(r, 6);
            using var b = new SolidBrush(Color.FromArgb(0x4a, 0x34, 0x2f));
            g.FillPath(b, path);
            using var accent = new SolidBrush(Color.FromArgb(0xe4, 0xb2, 0xa4));
            g.FillRectangle(accent, 0, 4, 3, Height - 8);
        }
        var dot = Phase switch { ZonePhase.Run => Color.FromArgb(0x3d, 0xbe, 0x78), ZonePhase.Wait => Color.FromArgb(0xe0, 0xa0, 0x45), ZonePhase.Bad => Color.FromArgb(0xe1, 0x5b, 0x5b), _ => Color.FromArgb(0x8d, 0x86, 0x7e) };
        using (var b = new SolidBrush(dot)) g.FillEllipse(b, 14, 16, 8, 8);
        TextRenderer.DrawText(g, ZoneName, Theme.H3, new Point(28, 10), Theme.SideText);
        TextRenderer.DrawText(g, Detail, Theme.Small, new Rectangle(14, 32, Width - 20, 20), Theme.SideMuted, TextFormatFlags.EndEllipsis);
    }
}

/// <summary>Vertical page layout: auto-height rows on top, one row that fills the rest.</summary>
public abstract class PageBase : UserControl
{
    protected readonly TableLayoutPanel Root;
    protected readonly ConsoleApp App;
    readonly List<Label> wrapped = new();

    protected PageBase(ConsoleApp app)
    {
        App = app;
        BackColor = Theme.Paper;
        Dock = DockStyle.Fill;
        // AutoScroll lives on Root. A Percent fill row (Add(..., fill:true)) consumes leftover
        // height and prevents vertical overflow; pages that must scroll should only use AutoSize rows.
        Root = new TableLayoutPanel
        {
            Dock = DockStyle.Fill,
            ColumnCount = 1,
            Padding = new Padding(16, 14, 16, 16),
            AutoScroll = true,
            BackColor = Theme.Paper,
        };
        Root.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100));
        Controls.Add(Root);
    }

    protected T Add<T>(T control, bool fill = false) where T : Control
    {
        Root.RowStyles.Add(fill ? new RowStyle(SizeType.Percent, 100) : new RowStyle(SizeType.AutoSize));
        Root.RowCount = Root.RowStyles.Count;
        control.Dock = fill ? DockStyle.Fill : DockStyle.Top;
        if (!fill) control.Anchor = AnchorStyles.Left | AnchorStyles.Top | AnchorStyles.Right;
        if (control is Label l) { wrapped.Add(l); l.MaximumSize = new Size(Math.Max(200, Width - 48), 0); }
        Root.Controls.Add(control, 0, Root.RowStyles.Count - 1);
        return control;
    }

    protected void Wrap(Label label) => wrapped.Add(label);

    protected override void OnResize(EventArgs e)
    {
        base.OnResize(e);
        foreach (var l in wrapped) l.MaximumSize = new Size(Math.Max(200, Width - 60), 0);
    }

    public abstract void Bind(RuntimeSnapshot snapshot);

    /// <summary>Card whose height follows a top-down flow of its children.</summary>
    protected static (Card Card, FlowLayoutPanel Body) MakeCard(string? title)
    {
        var card = new Card { AutoSize = true, AutoSizeMode = AutoSizeMode.GrowAndShrink };
        var body = new FlowLayoutPanel
        {
            FlowDirection = FlowDirection.TopDown,
            WrapContents = false,
            AutoSize = true,
            AutoSizeMode = AutoSizeMode.GrowAndShrink,
            Dock = DockStyle.Top,
            BackColor = Theme.Paper2,
        };
        if (title != null)
            body.Controls.Add(new Label { Text = title, Font = Theme.H3, AutoSize = true, Margin = new Padding(0, 0, 0, 8), ForeColor = Theme.Ink });
        card.Controls.Add(body);
        return (card, body);
    }

    protected static FlowLayoutPanel ButtonRow(params Control[] buttons)
    {
        var row = new FlowLayoutPanel { AutoSize = true, WrapContents = true, Margin = new Padding(0, 4, 0, 4), BackColor = Color.Transparent };
        row.Controls.AddRange(buttons);
        return row;
    }
}

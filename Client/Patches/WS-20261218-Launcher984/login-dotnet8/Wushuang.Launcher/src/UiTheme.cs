using System.Reflection;

namespace Wushuang.Launcher;

internal static class UiTheme
{
    public static readonly Color Panel = Color.FromArgb(12, 26, 44);
    public static readonly Color Field = Color.FromArgb(7, 17, 32);
    public static readonly Color Accent = Color.FromArgb(255, 206, 128);
    public static readonly Color Text = Color.FromArgb(223, 242, 255);
    public static readonly Color Muted = Color.FromArgb(147, 178, 199);
    public static readonly Color Border = Color.FromArgb(47, 89, 113);
    public const string FontName = "Microsoft YaHei UI";

    private static readonly Dictionary<string, Image> Cache = new(StringComparer.OrdinalIgnoreCase);

    public static Image Asset(string fileName)
    {
        if (Cache.TryGetValue(fileName, out var image))
            return image;

        var name = "Wushuang.Launcher.Assets." + fileName;
        using var stream = Assembly.GetExecutingAssembly().GetManifestResourceStream(name)
                           ?? throw new InvalidDataException("缺少皮肤素材：" + fileName);
        using var original = Image.FromStream(stream);
        image = new Bitmap(original);
        Cache[fileName] = image;
        return image;
    }

    public static Label MakeLabel(string text, float size, Color color, Rectangle bounds, FontStyle style = FontStyle.Regular) =>
        new()
        {
            Text = text,
            Font = new Font(FontName, size, style),
            ForeColor = color,
            BackColor = Color.Transparent,
            Bounds = bounds,
            AutoEllipsis = true
        };

    public static TextBox MakeTextBox(bool password = false) =>
        new()
        {
            BorderStyle = BorderStyle.None,
            BackColor = Field,
            ForeColor = Text,
            Font = new Font(FontName, 11f),
            UseSystemPasswordChar = password,
            MaxLength = 128
        };

    public static Panel WrapField(Control control, Rectangle bounds)
    {
        var panel = new Panel
        {
            Bounds = bounds,
            BackColor = Field,
            Padding = new Padding(12, Math.Max(5, (bounds.Height - 24) / 2), 12, 4)
        };
        panel.Paint += (_, e) =>
        {
            using var pen = new Pen(control.Focused ? Accent : Border);
            e.Graphics.DrawRectangle(pen, 0, 0, panel.Width - 1, panel.Height - 1);
        };
        control.Dock = DockStyle.Fill;
        control.GotFocus += (_, _) => panel.Invalidate();
        control.LostFocus += (_, _) => panel.Invalidate();
        panel.Controls.Add(control);
        return panel;
    }
}

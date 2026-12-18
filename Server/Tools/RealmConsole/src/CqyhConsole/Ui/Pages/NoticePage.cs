using CqyhConsole.Core;

namespace CqyhConsole.Ui.Pages;

public sealed class NoticePage : PageBase
{
    readonly TextBox text;
    readonly Label status;

    public NoticePage(ConsoleApp app) : base(app)
    {
        Add(Theme.Hint("临时公告在完整实现里走 Game 的 GM 通道（如 qfgg）。本次按要求不开发 GM 能力，本页只生成待发送文案并保存到 runtime\\logs，避免误接未完成协议。"));
        var (card, body) = MakeCard("本区公告草稿");
        text = new TextBox
        {
            Multiline = true, Height = 140, Width = 780, Font = Theme.Body,
            ScrollBars = ScrollBars.Vertical,
        };
        body.Controls.Add(text);
        var save = Theme.Ok("保存草稿到 logs");
        save.Click += (_, _) => SaveDraft();
        body.Controls.Add(ButtonRow(save));
        status = new Label { AutoSize = true, ForeColor = Theme.Muted, Margin = new Padding(0, 8, 0, 0) };
        body.Controls.Add(status);
        Add(card);
    }

    public override void Bind(RuntimeSnapshot s)
    {
        if (string.IsNullOrWhiteSpace(text.Text))
            text.Text = "【" + s.AreaName + "】今晚维护，请提前下线。";
        status.Text = "范围仅限当前 runtime：" + App.Settings.RuntimeRoot + " · 区服状态 " + Theme.PhaseText(s.Phase);
    }

    void SaveDraft()
    {
        try
        {
            var dir = Path.Combine(App.Settings.RuntimeRoot, "logs");
            Directory.CreateDirectory(dir);
            var path = Path.Combine(dir, "notice-draft-" + DateTime.Now.ToString("yyyyMMdd-HHmmss") + ".txt");
            File.WriteAllText(path, text.Text.Trim() + Environment.NewLine);
            status.Text = "已保存草稿：" + path + "（未向玩家发送）";
            status.ForeColor = Theme.Ready;
            App.AppendRun("公告草稿已保存（未发送）：" + path);
        }
        catch (Exception ex)
        {
            MessageBox.Show(this, ex.Message, "保存失败", MessageBoxButtons.OK, MessageBoxIcon.Error);
        }
    }
}

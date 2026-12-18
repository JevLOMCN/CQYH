using CqyhConsole.Core;

namespace CqyhConsole.Ui.Pages;

public sealed class NpcPage : PageBase
{
    readonly Label pathLabel;

    public NpcPage(ConsoleApp app) : base(app)
    {
        Add(Theme.Hint("场景摆放点在当前 runtime 的 commonconfig\\scene，不是 npc.txt 模板表。" +
                       "第一阶段提供正确路径入口，并尽量拉起本机刷怪/NPC 位置编辑器。"));
        pathLabel = Add(new Label { AutoSize = true, Font = Theme.Mono, ForeColor = Theme.Muted, Margin = new Padding(0, 0, 0, 10), MaximumSize = new Size(1000, 0) });
        var openScene = Theme.Ok("打开 scene 目录");
        var openNpc = Theme.Ghost("打开 npc.txt");
        var openEditor = Theme.Ghost("打开位置编辑器");
        openScene.Click += (_, _) => TryOpen(App.Settings.SceneDir, selectFile: false);
        openNpc.Click += (_, _) => TryOpen(GameFiles.NpcPath(App.Settings), selectFile: true);
        openEditor.Click += (_, _) =>
        {
            try
            {
                var exe = GameFiles.FindEditor("刷怪") ?? GameFiles.FindEditor("位置");
                GameFiles.Launch(exe);
            }
            catch (Exception ex)
            {
                MessageBox.Show(this, ex.Message, "编辑器", MessageBoxButtons.OK, MessageBoxIcon.Information);
            }
        };
        Add(ButtonRow(openScene, openNpc, openEditor));
        Add(Theme.Warn("改坐标后需按现有场景工具保存；不要手工拼二进制 SCN。重启 Game 后生效。"));
    }

    public override void Bind(RuntimeSnapshot s)
    {
        pathLabel.Text = "scene = " + App.Settings.SceneDir +
                         (Directory.Exists(App.Settings.SceneDir) ? "" : "（不存在）") +
                         "\nnpc.txt = " + GameFiles.NpcPath(App.Settings);
    }

    void TryOpen(string path, bool selectFile)
    {
        try
        {
            if (selectFile) GameFiles.OpenExplorer(path);
            else GameFiles.OpenExplorer(path);
        }
        catch (Exception ex)
        {
            MessageBox.Show(this, ex.Message, "打开", MessageBoxButtons.OK, MessageBoxIcon.Warning);
        }
    }
}

using System.Text;
using CqyhConsole.Core;
using CqyhConsole.Ui;

namespace CqyhConsole;

static class Program
{
    [STAThread]
    static void Main(string[] args)
    {
        Encoding.RegisterProvider(CodePagesEncodingProvider.Instance);
        int render = Array.IndexOf(args, "--render-pages");
        string? renderDir = render >= 0 && render + 1 < args.Length ? args[render + 1] : null;
        using var single = new Mutex(true, @"Local\CqyhConsole.Single", out bool first);
        if (!first && renderDir == null)
        {
            MessageBox.Show("开区管理控制台已经打开了一个。两个控制台同时启停会互相打架。", "开区管理控制台", MessageBoxButtons.OK, MessageBoxIcon.Information);
            return;
        }
        ApplicationConfiguration.Initialize();
        ConsoleSettings settings;
        try { settings = ConsoleSettings.Load(); }
        catch (Exception ex)
        {
            MessageBox.Show("console.json 读不出来：" + ex.Message, "开区管理控制台", MessageBoxButtons.OK, MessageBoxIcon.Error);
            return;
        }

        if (string.IsNullOrWhiteSpace(settings.Python) || !PythonFinder.IsUsable(settings.Python))
        {
            var found = PythonFinder.Find();
            if (found != null) settings.Python = found;
        }

        if (renderDir == null)
        {
            bool configured = IsConfigured(settings);
            if (string.IsNullOrWhiteSpace(settings.Python) || !PythonFinder.IsUsable(settings.Python))
            {
                // Still open setup so user can browse; also warn up front.
                MessageBox.Show(
                    "没有找到可用的 Python。\n\n请先安装 Python 3.11+（勾选 Add python.exe to PATH），然后在启动对话框里点「重新查找 Python」或「浏览…」。",
                    "需要安装 Python", MessageBoxButtons.OK, MessageBoxIcon.Warning);
            }

            using var setup = new SetupForm(settings, allowCancel: configured);
            var result = setup.ShowDialog();
            if (result != DialogResult.OK)
                return;
            if (!IsConfigured(settings) || !PythonFinder.IsUsable(settings.Python))
            {
                MessageBox.Show("目录或 Python 仍未配置完成。", "开区管理控制台", MessageBoxButtons.OK, MessageBoxIcon.Error);
                return;
            }
        }
        else if (!IsConfigured(settings))
        {
            MessageBox.Show("渲染模式需要有效的 console.json（runtimeRoot / python）。", "开区管理控制台", MessageBoxButtons.OK, MessageBoxIcon.Error);
            return;
        }

        var form = new MainForm(new ConsoleApp(settings));
        if (renderDir != null) form.RenderPagesOnShown(renderDir);
        Application.Run(form);
    }

    static bool IsConfigured(ConsoleSettings settings) =>
        !string.IsNullOrWhiteSpace(settings.RuntimeRoot)
        && Directory.Exists(settings.RuntimeRoot)
        && File.Exists(Path.Combine(settings.RuntimeRoot, "ws_runtime.py"));
}

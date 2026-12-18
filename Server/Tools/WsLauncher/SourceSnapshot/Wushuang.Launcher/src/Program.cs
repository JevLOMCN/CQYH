using Wushuang.Launcher.Core;
using Wushuang.Launcher;

internal static class Program
{
    [STAThread]
    private static void Main()
    {
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        Application.SetHighDpiMode(HighDpiMode.PerMonitorV2);

        try
        {
            DesktopShortcut.EnsureCurrentLauncher();

            var installationDirectory = Path.GetDirectoryName(Environment.ProcessPath) ?? AppContext.BaseDirectory;
            var configPath = LauncherPreferenceStore.GetPath(installationDirectory);
            var legacyPath = Path.Combine(installationDirectory, "launcher.json");
            LauncherMetadataFiles.HideRetainedMetadata(installationDirectory);
            Application.Run(new MainForm(ReleaseConfiguration.LoadSettings(configPath, installationDirectory, legacyPath), configPath, installationDirectory));
        }
        catch (Exception ex)
        {
            MessageBox.Show(ex.Message, ReleaseConfiguration.LauncherName + "启动失败",
                MessageBoxButtons.OK, MessageBoxIcon.Hand);
        }
    }
}

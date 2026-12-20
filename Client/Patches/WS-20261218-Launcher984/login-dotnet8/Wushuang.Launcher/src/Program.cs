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
            if(LauncherUpdate.RunWorker())return;
            DesktopShortcut.EnsureCurrentLauncher();

            var install = Path.GetDirectoryName(Environment.ProcessPath) ?? AppContext.BaseDirectory;
            var id = Convert.ToHexString(System.Security.Cryptography.SHA256.HashData(System.Text.Encoding.UTF8.GetBytes(install.ToUpperInvariant())))[..16];
            var configPath = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "CQYHLauncher", id, "preferences.dat");
            Application.Run(new MainForm(ReleaseConfiguration.LoadSettings(configPath), configPath));
        }
        catch (Exception)
        {
            MessageBox.Show("登录器初始化失败，请重新打开或联系客服。", ReleaseConfiguration.LauncherName + "启动失败",
                MessageBoxButtons.OK, MessageBoxIcon.Hand);
        }
    }
}

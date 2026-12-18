using System.Reflection;
using System.Security.Cryptography;
using System.Text;
using Wushuang.Launcher;
using Wushuang.Launcher.Core;

internal static class Program
{
    private static void Check(bool ok, string name) { if (!ok) throw new Exception("FAIL: " + name); Console.WriteLine("PASS: " + name); }
    [STAThread]
    private static void Main()
    {
        var directory = Path.Combine(Path.GetTempPath(), "WsLauncherStorageTests-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(directory);
        try
        {
            var installation = Path.Combine(directory, "install"); Directory.CreateDirectory(Path.Combine(installation, "Binaries", "Win64"));
            File.WriteAllBytes(Path.Combine(installation, LauncherSettings.GameRelativePath), [0]);
            var path = Path.Combine(directory, "private", "preferences.dat"); var legacy = Path.Combine(installation, "launcher.json");
            File.WriteAllText(legacy, "{\"ClientRoot\":\"C:\\\\old-client\",\"PromotionUuid\":\"own-test-promo\",\"LaunchMode\":\"Sdo\",\"NetworkTimeoutSeconds\":25}");
            File.SetAttributes(legacy, FileAttributes.Hidden);
            var legacyBytes = File.ReadAllBytes(legacy);
            var loaded = LauncherPreferenceStore.Load(path, legacy);
            Check(loaded.ClientRoot == @"C:\old-client" && loaded.PromotionUuid == "own-test-promo", "hidden legacy preference JSON migrates without losing values");
            Check(legacyBytes.SequenceEqual(File.ReadAllBytes(legacy)) && (File.GetAttributes(legacy) & FileAttributes.Hidden) != 0, "legacy JSON content retained and hidden");
            var bytes = File.ReadAllBytes(path);
            Check(bytes.AsSpan().StartsWith(Encoding.ASCII.GetBytes("WSPF1")) && !Encoding.UTF8.GetString(bytes).Contains("ClientRoot"), "preferences stored as protected binary rather than renamed JSON");
            var wrongContext = false;
            try { ProtectedData.Unprotect(bytes[5..], null, DataProtectionScope.CurrentUser); } catch (CryptographicException) { wrongContext = true; }
            Check(wrongContext, "preference DPAPI payload requires its own context entropy");
            Check(LauncherPreferenceStore.Load(path).NetworkTimeoutSeconds == 25, "DPAPI preferences roundtrip");
            loaded.NetworkTimeoutSeconds = 26; File.SetAttributes(path, FileAttributes.Hidden); LauncherPreferenceStore.Save(path, loaded);
            Check(LauncherPreferenceStore.Load(path).NetworkTimeoutSeconds == 26 && (File.GetAttributes(path) & FileAttributes.Hidden) != 0, "existing hidden protected preferences save without access denied");
            Check(legacyBytes.SequenceEqual(File.ReadAllBytes(legacy)), "subsequent preference save never rewrites root launcher JSON");
            var tampered = bytes.ToArray(); tampered[^1] ^= 1; var tamperedPath = Path.Combine(directory, "tampered.dat"); File.WriteAllBytes(tamperedPath, tampered);
            var rejected = false; try { LauncherPreferenceStore.Load(tamperedPath); } catch (CryptographicException) { rejected = true; }
            Check(rejected, "tampered DPAPI preferences rejected");
            var appdata = LauncherPreferenceStore.GetPath(installation);
            Check(appdata.StartsWith(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), StringComparison.OrdinalIgnoreCase) && appdata.EndsWith("preferences.dat"), "production preference path is per-user AppData");
            Check(appdata == LauncherPreferenceStore.GetPath(installation.ToUpperInvariant()), "installation identity is stable across path casing");
            var resolved = ReleaseConfiguration.LoadSettings(path, installation, legacy);
            Check(resolved.ClientRoot == installation, "private preference location does not break adjacent-client detection");
            Check(resolved.ListUrl == "http://127.0.0.1:8080/http/list.txt", "compiled HTTP list URL retained");
            resolved.ApplyServerList(ServerListService.Parse("[登录设置]\nAccountSrvHost=127.0.0.1:8011\n[服务器列表]\n本地|local1|本机|127.0.0.1:18701|0|0||1|1|true"));
            Check(resolved.AccountServer == "127.0.0.1:8011", "account endpoint still follows HTTP list parsing");

            var credential = Path.Combine(installation, "remembered-login.dat"); CredentialStore.Save(credential, "testown", "only-test-password"); var credentialBytes = File.ReadAllBytes(credential);
            using (var form = new MainForm(resolved, path, installation))
            {
                var settings = (Control)typeof(MainForm).GetField("_settingsButton", BindingFlags.Instance | BindingFlags.NonPublic)!.GetValue(form)!;
                Check(!settings.Visible && !settings.Enabled && !settings.TabStop && !form.Controls.Contains(settings), "settings control hidden disabled unfocusable and absent from control tree");
                typeof(MainForm).GetMethod("SetBusy", BindingFlags.Instance | BindingFlags.NonPublic)!.Invoke(form, [false]);
                Check(!settings.Enabled && !settings.Visible, "busy-state transition cannot reenable settings");
                Check(typeof(MainForm).GetMethod("OnSettingsClick", BindingFlags.Instance | BindingFlags.NonPublic) is null, "settings click access route removed");
                var actualCredentialPath = (string)typeof(MainForm).GetProperty("CredentialPath", BindingFlags.Instance | BindingFlags.NonPublic)!.GetValue(form)!;
                Check(actualCredentialPath == credential, "remembered credentials retain original installation path");
            }
            Check(credentialBytes.SequenceEqual(File.ReadAllBytes(credential)), "existing sealed credentials not migrated or rewritten");

            var manifest = Path.Combine(installation, "local_manifest.json"); File.WriteAllText(manifest, "{\"version\":1}"); File.SetAttributes(manifest, FileAttributes.Hidden);
            var old = File.ReadAllBytes(manifest); var backup = Path.Combine(directory, "manifest-backup.dat"); File.Copy(manifest, backup);
            var staged = Path.Combine(directory, "staged-manifest.dat"); File.WriteAllText(staged, "{\"version\":2}");
            LauncherMetadataFiles.MoveReplacingPreservingHidden(staged, manifest);
            Check(File.ReadAllText(manifest).Contains(":2") && (File.GetAttributes(manifest) & FileAttributes.Hidden) != 0, "hidden update manifest can be replaced without access denied");
            LauncherMetadataFiles.CopyReplacingPreservingHidden(backup, manifest);
            Check(old.SequenceEqual(File.ReadAllBytes(manifest)) && (File.GetAttributes(manifest) & FileAttributes.Hidden) != 0, "update rollback restores content and hidden attribute");
            var before = File.ReadAllBytes(manifest); LauncherMetadataFiles.HideRetainedMetadata(installation);
            Check(before.SequenceEqual(File.ReadAllBytes(manifest)) && legacyBytes.SequenceEqual(File.ReadAllBytes(legacy)), "metadata visibility operation leaves both JSON contents unchanged");
            Console.WriteLine("All UI/storage tests passed; only owned temporary files and test credentials were used. No real login or privileged executable was launched.");
        }
        finally
        {
            foreach (var file in Directory.EnumerateFiles(directory, "*", SearchOption.AllDirectories)) File.SetAttributes(file, FileAttributes.Normal);
            Directory.Delete(directory, true);
        }
    }
}

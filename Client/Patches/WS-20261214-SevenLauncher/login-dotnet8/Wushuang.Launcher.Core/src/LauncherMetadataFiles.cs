namespace Wushuang.Launcher.Core;

public static class LauncherMetadataFiles
{
    public static void HideIfExists(string path)
    {
        if (!File.Exists(path)) return;
        var attributes = File.GetAttributes(path);
        if ((attributes & FileAttributes.Hidden) == 0) File.SetAttributes(path, attributes | FileAttributes.Hidden);
    }
    public static void HideRetainedMetadata(string installationDirectory)
    {
        HideIfExists(Path.Combine(installationDirectory, "launcher.json"));
        HideIfExists(Path.Combine(installationDirectory, "local_manifest.json"));
    }
    public static void MoveReplacingPreservingHidden(string source, string target) =>
        Replace(target, () => File.Move(source, target, overwrite: true));
    public static void CopyReplacingPreservingHidden(string source, string target) =>
        Replace(target, () => File.Copy(source, target, overwrite: true));
    private static void Replace(string target, Action replace)
    {
        var exists = File.Exists(target);
        var attributes = exists ? File.GetAttributes(target) : FileAttributes.Normal;
        var wasHidden = (attributes & FileAttributes.Hidden) != 0;
        var hide = wasHidden || Path.GetFileName(target).Equals("local_manifest.json", StringComparison.OrdinalIgnoreCase);
        try
        {
            // Windows cannot overwrite a hidden destination using ordinary Create semantics.
            // Change only Hidden; readonly and other update protections retain their existing behavior.
            if (wasHidden) File.SetAttributes(target, attributes & ~FileAttributes.Hidden);
            replace();
        }
        finally
        {
            if (hide && File.Exists(target)) HideIfExists(target);
        }
    }
}

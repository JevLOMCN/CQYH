namespace Wushuang.Launcher;

// Never identify a client by a folder name, historical preference or build path.
internal static class ClientRootDirectory
{
    private static readonly string[] Required = [
        "Binaries/Win64/MMOGame-Win64-Shipping.exe",
        "Binaries/Win64/libcrypto-1_1-x64.dll",
        "MMOGame/Config/00000.pak"];
    public static string FromExecutable(string? processPath, string baseDirectory) =>
        Path.GetFullPath(string.IsNullOrWhiteSpace(processPath)
            ? baseDirectory : Path.GetDirectoryName(Path.GetFullPath(processPath))!);
    public static string[] MissingFiles(string root) =>
        Required.Where(p => !File.Exists(Path.Combine(root, p))).ToArray();
    public static void Require(string root)
    {
        var missing = MissingFiles(root);
        if (missing.Length != 0) throw new DirectoryNotFoundException(
            "没找到完整客户端。请将登录器放在包含 Binaries 和 MMOGame 的目录，目录名称不限。\n检测目录：" + root + "\n缺少：" + string.Join("、", missing));
    }
}

namespace Wushuang.Launcher.Core;

// Build input is embedded in the runtime assembly, never emitted as a key file.
internal static class BundledSwvenTables
{
    private static readonly Lazy<byte[]> Value = new(() =>
    {
        using var source = typeof(BundledSwvenTables).Assembly.GetManifestResourceStream("Swven.ResourceTables")
            ?? throw new InvalidDataException("内置资源支持数据缺失，请重新获取登录器。");
        using var output = new MemoryStream(); source.CopyTo(output);
        var data = output.ToArray();
        if (data.Length != 1536 || Enumerable.Range(0, 6).Any(i => data.Skip(i * 256).Take(256).Distinct().Count() != 256))
            throw new InvalidDataException("内置资源支持数据无效。");
        return data;
    });
    public static byte[] Load() => (byte[])Value.Value.Clone();
}

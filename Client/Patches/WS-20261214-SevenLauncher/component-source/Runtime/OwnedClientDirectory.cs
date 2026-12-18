static class OwnedClientDirectory
{
    public static string Read(string output)
    {
        var root = File.ReadAllText(Path.Combine(output, "client-root.txt")).Trim();
        if (string.IsNullOrWhiteSpace(root) || !Path.IsPathFullyQualified(root))
            throw new InvalidDataException("Missing owned client directory metadata");
        return Path.GetFullPath(root);
    }
}

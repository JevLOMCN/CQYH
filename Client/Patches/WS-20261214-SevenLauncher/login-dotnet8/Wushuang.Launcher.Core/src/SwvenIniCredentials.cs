using System.Text;

namespace Wushuang.Launcher.Core;

public static class SwvenIniCredentials
{
    public static string ReadDefaultUsername(string clientRoot)
    {
        var path = Path.Combine(clientRoot, "launcher.ini");
        if (!File.Exists(path))
            return "";

        foreach (var raw in File.ReadAllText(path, Encoding.UTF8).Split('\n'))
        {
            var line = raw.Trim();
            if (line.StartsWith("username=", StringComparison.OrdinalIgnoreCase))
                return line["username=".Length..].Trim();
        }

        return "";
    }
}
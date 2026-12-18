namespace Wushuang.Launcher.Core;

internal static class SwvenInjectDlls
{
    public static IReadOnlyList<string> Resolve(string clientRoot, SwvenHookProfile profile)
    {
        var list = new List<string>
        {
            Path.GetFullPath(Path.Combine(clientRoot, profile.InjectDllRelative))
        };

        foreach (var cand in new[]
                 {
                     Path.Combine(clientRoot, "sdktrace64.dll"),
                     Path.Combine(clientRoot, "Binaries", "Win64", "sdktrace64.dll"),
                     @"C:\cqyhtools\sdktrace64.dll"
                 })
        {
            if (!File.Exists(cand))
                continue;
            list.Add(Path.GetFullPath(cand));
            break;
        }

        return list;
    }

    public static void ApplySdkTraceEnvironment(IDictionary<string, string> env, IReadOnlyList<string> dlls)
    {
        if (dlls.Any(p => Path.GetFileName(p).Equals("sdktrace64.dll", StringComparison.OrdinalIgnoreCase)))
            env["SDKTRACE_FAKE"] = "1";
    }
}
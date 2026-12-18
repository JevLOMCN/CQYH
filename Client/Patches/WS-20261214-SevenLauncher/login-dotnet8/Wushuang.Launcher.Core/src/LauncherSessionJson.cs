using System.Text.Json.Nodes;

namespace Wushuang.Launcher.Core;

// These field names are part of the adapter protocol. Avoid reflection on compiler-generated types.
public static class LauncherSessionJson
{
    public static string Encode(string account, string password, string root, string accountEndpoint,
        string supportUrl, string rechargeUrl, string gameEndpoint, string regionName, string windowTitle)
    {
        return new JsonObject
        {
            ["Account"] = account,
            ["Password"] = password,
            ["Profile"] = new JsonObject
            {
                ["ClientDirectory"] = root,
                ["AccountEndpoint"] = accountEndpoint,
                ["SupportUrl"] = supportUrl,
                ["RechargeUrl"] = rechargeUrl,
                ["GameEndpoint"] = gameEndpoint,
                ["RegionName"] = regionName,
                ["WindowTitle"] = windowTitle
            }
        }.ToJsonString();
    }
}

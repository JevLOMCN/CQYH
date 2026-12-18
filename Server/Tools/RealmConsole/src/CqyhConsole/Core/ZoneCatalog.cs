using System.Text.Json;
namespace CqyhConsole.Core;
public sealed record ZoneEntry(string Name,string Runtime);
public static class ZoneCatalog
{
    static string PathFor=>Path.Combine(AppContext.BaseDirectory,"zones.json");
    public static List<ZoneEntry> Load(ConsoleSettings active)
    {
        List<ZoneEntry> zones;
        try{zones=File.Exists(PathFor)?JsonSerializer.Deserialize<List<ZoneEntry>>(File.ReadAllText(PathFor))??new():new();}catch{zones=new();}
        if(!zones.Any(z=>ConsoleSettings.Normalize(z.Runtime).Equals(ConsoleSettings.Normalize(active.RuntimeRoot),StringComparison.OrdinalIgnoreCase)))zones.Add(new("当前分区",active.RuntimeRoot));
        return zones;
    }
    public static void Add(ConsoleSettings active,string name,string runtime)
    {
        var zones=Load(active);zones.RemoveAll(z=>ConsoleSettings.Normalize(z.Runtime).Equals(ConsoleSettings.Normalize(runtime),StringComparison.OrdinalIgnoreCase));zones.Add(new(name,runtime));File.WriteAllText(PathFor,JsonSerializer.Serialize(zones,new JsonSerializerOptions{WriteIndented=true}));
    }
}

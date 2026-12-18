using System.Text.Json.Nodes;
namespace CqyhConsole.Core;
public static class HiddenLaunchPolicy
{
    public static void Watch(ConsoleSettings settings,string root)
    {
        var source=Path.Combine(AppContext.BaseDirectory,"Templates/hide_service_windows.py");
        if(!File.Exists(source))return;
        var helper=Path.Combine(root,"hide_service_windows.py");
        File.Copy(source,helper,true);
        var info=new System.Diagnostics.ProcessStartInfo(settings.Python){UseShellExecute=false,CreateNoWindow=true,WorkingDirectory=root};
        info.ArgumentList.Add(helper);
        using var process=System.Diagnostics.Process.Start(info);
    }
    public static void Apply(string root)
    {
        var path=Path.Combine(root,"launcher.json");var obj=File.Exists(path)?JsonNode.Parse(File.ReadAllText(path))!.AsObject():new JsonObject();
        obj["display_mode"]="background";
        var modes=obj["service_display_modes"] as JsonObject??new JsonObject();
        foreach(var k in modes.Select(x=>x.Key).ToArray())modes[k]="background";
        obj["service_display_modes"]=modes;
        var text=obj.ToJsonString(new(){WriteIndented=true});
        if(!File.Exists(path))File.WriteAllText(path,text);else if(File.ReadAllText(path)!=text)EditableTable.SaveBytes(path,System.Text.Encoding.UTF8.GetBytes(text));
        var control=Path.Combine(root,"control.py");
        if(File.Exists(control)){
            var bytes=File.ReadAllBytes(control);var old=System.Text.Encoding.UTF8.GetString(bytes);
            var updated=old.Replace("if changed and any(alive(r) for r in state['processes'].values()):","if changed and any(alive(r) for n,r in state['processes'].items() if n in CORE):",StringComparison.Ordinal);
            if(old!=updated)EditableTable.SaveBytes(control,System.Text.Encoding.UTF8.GetBytes(updated),bytes);
        }
    }
}

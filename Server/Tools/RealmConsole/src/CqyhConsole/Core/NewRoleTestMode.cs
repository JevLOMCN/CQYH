using System.Text;
namespace CqyhConsole.Core;
public static class NewRoleTestMode
{
    public static string LevelPath(ConsoleSettings s)=>Path.Combine(s.Bin,"new-role-level55.flag");
    public static bool ReadLevel55(ConsoleSettings s)=>File.Exists(LevelPath(s)) && File.ReadAllText(LevelPath(s)).Trim()=="1";
    public static void SaveLevel55(ConsoleSettings s,bool enabled)
    {
        var path=LevelPath(s);
        Directory.CreateDirectory(s.Bin);
        var bytes=Encoding.ASCII.GetBytes(enabled?"1\n":"0\n");
        if(File.Exists(path)) EditableTable.SaveBytes(path,bytes);
        else File.WriteAllBytes(path,bytes);
    }
    public static string PathFor(ConsoleSettings s)=>Path.Combine(s.Bin,"new-role-test-mode.flag");
    public static bool Read(ConsoleSettings s)=>File.Exists(PathFor(s))&&File.ReadAllText(PathFor(s)).Trim()=="1";
    public static void Save(ConsoleSettings s,bool enabled)
    {
        var path=PathFor(s);Directory.CreateDirectory(s.Bin);var bytes=Encoding.ASCII.GetBytes(enabled?"1\n":"0\n");
        if(File.Exists(path))EditableTable.SaveBytes(path,bytes);else File.WriteAllBytes(path,bytes);
    }
}

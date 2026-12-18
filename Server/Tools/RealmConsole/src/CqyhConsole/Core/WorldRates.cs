using System.Text;
using System.Text.RegularExpressions;
namespace CqyhConsole.Core;
public static class WorldRates
{
    public static readonly decimal[] Experience={1,2,5,10,20};
    public static readonly decimal[] Drops={0.5m,0.6m,0.7m,0.8m,0.9m,1,1.2m,1.5m,2,2.5m,3};
    public static string PathFor(ConsoleSettings s)=>Path.Combine(s.GlobalConfig,"gameworldconfig.lua");
    static Regex Field(string name)=>new(@"(?m)^(?<prefix>\s*"+name+@"\s*=\s*)[0-9]+");
    public static (decimal Exp,decimal Drop) Read(ConsoleSettings s){
        var text=File.ReadAllText(PathFor(s),Encoding.UTF8);
        decimal Value(string key){var m=Field(key).Match(text);if(!m.Success)throw new InvalidDataException("缺少配置："+key);return decimal.Parse(Regex.Match(m.Value,@"[0-9]+$").Value)/10000m;}
        return(Value("nGlobalExpRate"),Value("nGlobalDropRate"));
    }
    public static void Save(ConsoleSettings s,decimal exp,decimal drop){
        if(!Experience.Contains(exp)||!Drops.Contains(drop))throw new ArgumentException("经验或爆率不在允许选项内");
        var path=PathFor(s);var raw=File.ReadAllBytes(path);var bom=raw.AsSpan().StartsWith(new byte[]{239,187,191});var text=Encoding.UTF8.GetString(raw,bom?3:0,raw.Length-(bom?3:0));
        foreach(var pair in new[]{("nGlobalExpRate",exp),("nGlobalDropRate",drop)}){
            var rx=Field(pair.Item1);if(rx.Matches(text).Count!=1)throw new InvalidDataException("配置缺失或重复："+pair.Item1);
            text=rx.Replace(text,m=>m.Groups["prefix"].Value+((int)(pair.Item2*10000)).ToString(System.Globalization.CultureInfo.InvariantCulture));
        }
        var bytes=Encoding.UTF8.GetBytes(text);EditableTable.SaveBytes(path,bom?new byte[]{239,187,191}.Concat(bytes).ToArray():bytes,raw);
    }
}

using System.Text;
using System.Text.RegularExpressions;

namespace CqyhConsole.Core;
public sealed record CommandAccess(bool AllowPlayers,string[] Gms);
public static class CommandSettings
{
    public static string PathFor(ConsoleSettings s)=>Path.Combine(s.GlobalConfig,"msconfig.lua");
    public static CommandAccess Read(string path)
    {
        var text=File.ReadAllText(path,Encoding.UTF8);
        var active=Regex.Replace(text,@"--[^\r\n]*","");
        var match=Regex.Match(active,@"\bbGmComandEnable\s*=\s*(true|false)");
        if(!match.Success)throw new InvalidDataException("缺少真实开关 bGmComandEnable");
        var block=Regex.Match(active,@"GmRoleName\s*=\s*\{(?<body>[^}]+)\}");
        var names=Regex.Matches(block.Groups["body"].Value,"szRoleName[0-9]+\\s*=\\s*\"([^\"]*)\"").Select(x=>x.Groups[1].Value).Where(x=>x.Length>0).ToArray();
        return new(match.Groups[1].Value=="false",names);
    }
    public static void Save(string path,bool allowPlayers,IEnumerable<string> gmNames)
    {
        var names=gmNames.Select(x=>x.Trim()).Where(x=>x.Length>0).Distinct(StringComparer.Ordinal).ToArray();
        if(names.Length>10||names.Any(x=>Encoding.UTF8.GetByteCount(x)>32||x.IndexOfAny(new[]{'"','\\','\r','\n','\0'})>=0))throw new ArgumentException("最多10个GM角色名；名称不能超过32个UTF-8字节或包含引号、反斜线。");
        if(!allowPlayers&&names.Length==0)throw new ArgumentException("关闭普通玩家命令前，请至少保留一个GM角色名。");
        var bytes=File.ReadAllBytes(path);var bom=bytes.AsSpan().StartsWith(new byte[]{239,187,191});var text=Encoding.UTF8.GetString(bytes).TrimStart('\ufeff');
        var found=false;
        text=Regex.Replace(text,@"(?m)^(?<before>\s*bGmComandEnable\s*=\s*)(true|false)",m=>{found=true;return m.Groups["before"].Value+(allowPlayers?"false":"true");});
        if(!found)throw new InvalidDataException("没有找到可写开关");
        var block=Regex.Match(text,@"GmRoleName\s*=\s*\{[^}]*\}");
        if(!block.Success)throw new InvalidDataException("没有找到GM名单区块");
        var replacement="GmRoleName = {\r\n"+string.Join("\r\n",Enumerable.Range(0,10).Select(i=>$"        szRoleName{i} = \"{(i<names.Length?names[i]:"")}\","))+"\r\n    }";
        text=text[..block.Index]+replacement+text[(block.Index+block.Length)..];
        EditableTable.SaveBytes(path,(bom?new byte[]{239,187,191}:Array.Empty<byte>()).Concat(Encoding.UTF8.GetBytes(text)).ToArray(),bytes);
    }
}

using System.Globalization;
using System.Text;
namespace CqyhConsole.Core;
public static class WeaponUpgradeRates
{
    public sealed record Options(bool Enabled,int[] Percent);
    public static Options Defaults()=>new(false,Enumerable.Repeat(100,7).ToArray());
    public static string PathFor(ConsoleSettings settings)=>Path.Combine(settings.SettingDir,"ws_weapon_upgrade_rates.txt");
    public static Options Parse(string text)
    {
        if(Encoding.UTF8.GetByteCount(text)>4096)throw new InvalidDataException("武器升级概率配置不能超过4096字节");
        var values=new Dictionary<string,int>(StringComparer.Ordinal);
        foreach(var raw in text.TrimStart('\uFEFF').Split('\n'))
        {
            var line=raw.Trim(' ','\t','\r');if(line.Length==0||line.StartsWith('#'))continue;
            var at=line.IndexOf('=');if(at<0)throw new InvalidDataException("概率格式应为 名称=整数");
            var key=line[..at].Trim(' ','\t','\r');var value=line[(at+1)..].Trim(' ','\t','\r');
            if(key!="enabled"&&(key.Length!=5||!key.StartsWith("step",StringComparison.Ordinal)||key[4]<'1'||key[4]>'7'))throw new InvalidDataException("未知概率配置项："+key);
            if(value.Length==0||value.Any(c=>c<'0'||c>'9')||!int.TryParse(value,NumberStyles.None,CultureInfo.InvariantCulture,out var n)||!values.TryAdd(key,n))throw new InvalidDataException("概率配置重复或不是整数");
            if(key=="enabled"?(n<0||n>1):(n<10||n>100||n%10!=0))throw new InvalidDataException("成功率只能选择10%至100%的十个档位");
        }
        if(values.Count!=8)throw new InvalidDataException("必须配置开关和1至7档全部成功率");
        return new(values["enabled"]==1,Enumerable.Range(1,7).Select(i=>values["step"+i]).ToArray());
    }
    public static Options Read(ConsoleSettings settings)=>File.Exists(PathFor(settings))?Parse(File.ReadAllText(PathFor(settings),new UTF8Encoding(false,true))):Defaults();
    public static string Serialize(Options value)
    {
        if(value.Percent.Length!=7)throw new InvalidDataException("需要7档成功率");
        var text="# Sanye per-step probability. Disabled preserves material-based reference chance.\nenabled="+(value.Enabled?"1":"0")+"\n"+string.Join("\n",value.Percent.Select((n,i)=>"step"+(i+1)+"="+n.ToString(CultureInfo.InvariantCulture)))+"\n";
        Parse(text);return text;
    }
    public static void Save(ConsoleSettings settings,Options value)
    {
        var bytes=Encoding.UTF8.GetBytes(Serialize(value));var path=PathFor(settings);
        if(!Directory.Exists(settings.SettingDir))throw new DirectoryNotFoundException("找不到本分区配置目录");
        if(File.Exists(path)){EditableTable.SaveBytes(path,bytes,File.ReadAllBytes(path));return;}
        var temp=path+".console-"+Guid.NewGuid().ToString("N");try{File.WriteAllBytes(temp,bytes);File.Move(temp,path,false);}finally{if(File.Exists(temp))File.Delete(temp);}
    }
}

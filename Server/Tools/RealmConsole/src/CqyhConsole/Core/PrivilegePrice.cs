using System.Globalization;
using System.Text;
namespace CqyhConsole.Core;
public static class PrivilegePrice
{
    public const int Default = 288;
    public static string PathFor(ConsoleSettings settings) => Path.Combine(settings.SettingDir,"ws_privilege_price.txt");
    public const int DefaultDays = 7;
    public sealed record Options(int Price,int Days);
    public static int Parse(string text) => ParseOptions(text).Price;
    public static Options ParseOptions(string text)
    {
        if(Encoding.UTF8.GetByteCount(text)>4096)throw new InvalidDataException("特权价格/时长配置不能超过4096字节");
        int? price=null,days=null;
        foreach(var raw in text.TrimStart('\uFEFF').Split('\n'))
        {
            var line=raw.Trim(' ','\t','\r');if(line.Length==0||line.StartsWith('#'))continue;
            var at=line.IndexOf('=');
            if(at<0)throw new InvalidDataException("特权配置格式应为 名称=整数");
            var key=line[..at].Trim(' ','\t','\r');
            if(key!="supreme_yuanbao"&&key!="supreme_days")throw new InvalidDataException("特权配置仅支持 supreme_yuanbao 与 supreme_days");
            var value=line[(at+1)..].Trim(' ','\t','\r');
            if(value.Length==0||value.Any(c=>c<'0'||c>'9')||!int.TryParse(value,NumberStyles.None,CultureInfo.InvariantCulture,out var amount))throw new InvalidDataException("价格/天数必须填写整数");
            if(key=="supreme_yuanbao") {if(price.HasValue)throw new InvalidDataException("价格配置重复");price=amount;}
            else {if(days.HasValue||amount<1||amount>365)throw new InvalidDataException("有效期应为1至365天，且不能重复配置");days=amount;}
        }
        return new Options(price??throw new InvalidDataException("缺少 supreme_yuanbao 价格配置"),days??DefaultDays);
    }
    public static Options ReadOptions(ConsoleSettings settings)
    {
        var path=PathFor(settings);return File.Exists(path)?ParseOptions(File.ReadAllText(path,new UTF8Encoding(false,true))):new Options(Default,DefaultDays);
    }
    public static int Read(ConsoleSettings settings)
    {
        return ReadOptions(settings).Price;
    }
    public static void Save(ConsoleSettings settings,string input) => Save(settings,input,ReadOptions(settings).Days);
    public static void Save(ConsoleSettings settings,string input,int days)
    {
        var options=ParseOptions("supreme_yuanbao="+input.Trim()+"\nsupreme_days="+days.ToString(CultureInfo.InvariantCulture));
        var price=options.Price;
        if(!Directory.Exists(settings.SettingDir))throw new DirectoryNotFoundException("请先选择正确分区，找不到配置目录："+settings.SettingDir);
        var path=PathFor(settings);
        var bytes=Encoding.UTF8.GetBytes("# Mafa Supreme purchase price and validity; 0 yuanbao means free.\nsupreme_yuanbao="+price.ToString(CultureInfo.InvariantCulture)+"\nsupreme_days="+options.Days.ToString(CultureInfo.InvariantCulture)+"\n");
        if(File.Exists(path)){var old=File.ReadAllBytes(path);EditableTable.SaveBytes(path,bytes,old);return;}
        var temp=path+".console-"+Guid.NewGuid().ToString("N");
        try{File.WriteAllBytes(temp,bytes);File.Move(temp,path,false);}finally{if(File.Exists(temp))File.Delete(temp);}
    }
}

using System.Globalization;
using System.Text;
namespace CqyhConsole.Core;

public sealed record SiegePlan(long Id,int Start,int End,int Mode,int Leader,int LeaderCount,int Member,int MemberCount)
{
    public static int Epoch(DateTime local) => checked((int)new DateTimeOffset(local).ToUnixTimeSeconds());
    public static DateTime Local(int seconds) => DateTimeOffset.FromUnixTimeSeconds(seconds).LocalDateTime;
    public static SiegePlan? Load(string file)
    {
        if (!File.Exists(file)) return null;
        var f=File.ReadAllText(file).Split((char[]?)null,StringSplitOptions.RemoveEmptyEntries);
        if(f.Length!=9 || f[0]!="WS1") throw new InvalidDataException("临时赛程格式异常，请检查文件。");
        int N(int i)=>int.Parse(f[i],CultureInfo.InvariantCulture);
        return new(long.Parse(f[1],CultureInfo.InvariantCulture),N(2),N(3),N(4),N(5),N(6),N(7),N(8));
    }
    public void Save(string file,int now,SiegePlan? previous)
    {
        if(Id<=0 || Start<=0 || End<=now || End<=Start || (End-Start)%60!=0 || Mode is <0 or >2)
            throw new InvalidDataException("结束时间须晚于现在和开始时间，时长按整分钟设置。");
        if(Mode==1 && (Leader<0 || Member<0 || (Leader==0 && Member==0) ||
            (Leader==0?LeaderCount!=0:LeaderCount<1) || (Member==0?MemberCount!=0:MemberCount<1)))
            throw new InvalidDataException("请至少为一类成员设置有效奖励和数量。");
        using var gate=new FileStream(file+".lock",FileMode.OpenOrCreate,FileAccess.Write,FileShare.None);
        var current=Load(file);
        if(current!=previous)throw new IOException("赛程已被其他窗口更改，请重新打开。");
        if(current!=null && current.Start<=now && now<current.End)
            throw new InvalidOperationException("当前赛程已开始，结束后才能安排下一场。");
        string temp=file+"."+Guid.NewGuid().ToString("N")+".tmp";
        try{
            File.WriteAllText(temp,FormattableString.Invariant($"WS1 {Id} {Start} {End} {Mode} {Leader} {LeaderCount} {Member} {MemberCount}\n"),Encoding.ASCII);
            File.Move(temp,file,true);
        }finally{if(File.Exists(temp)) File.Delete(temp);}
    }
}

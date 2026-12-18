using CqyhConsole.Core;
using System.Text;

namespace CqyhConsole.Ui;

internal sealed class SiegeForm : Form
{
    readonly DateTimePicker begin=Picker(), end=Picker();
    readonly NumericUpDown minutes=Number(1, 10000000,10), leader=Number(), member=Number(), lc=Number(1), mc=Number(1);
    readonly ComboBox reward=new(){DropDownStyle=ComboBoxStyle.DropDownList,Width=224};
    readonly Label status=Note(""), hints=Note(""), summary=Note("");
    readonly System.Windows.Forms.Timer timer=new(){Interval=1000};
    readonly Dictionary<int,(string Name,int Limit)> items=new();
    readonly string file,report;
    SiegePlan? existing;
    bool changing,instant;
    static NumericUpDown Number(int min=0,int max=int.MaxValue,int val=0)=>new(){Width=120,Maximum=max,Minimum=min,Value=Math.Max(val,min)};
    static DateTimePicker Picker()=>new(){Format=DateTimePickerFormat.Custom,CustomFormat="yyyy-MM-dd HH:mm",Width=202};
    static Label Note(string text)=>new(){Text=text,AutoSize=true,MaximumSize=new Size(660,0),Margin=new Padding(3,6,3,6),ForeColor=Theme.Ink};
    static FlowLayoutPanel Row(params Control[] children){
        var line=new FlowLayoutPanel{AutoSize=true,WrapContents=false,Margin=new Padding(0,4,0,4)};
        line.Controls.AddRange(children);return line;
    }
    public SiegeForm(string runtime)
    {
        Text="临时攻城 · 沙巴克";Font=Theme.Body;BackColor=Color.White;
        StartPosition=FormStartPosition.CenterParent;AutoScaleMode=AutoScaleMode.Dpi;
        ClientSize=new Size(740,550);MinimumSize=new Size(660,500);
        var bin=Path.Combine(runtime,"bin");
        file=Path.Combine(bin,"ws-sabac-once.txt");report=Path.Combine(bin,"ws-sabac-status.txt");
        var box=new FlowLayoutPanel{Dock=DockStyle.Fill,AutoScroll=true,FlowDirection=FlowDirection.TopDown,WrapContents=false,Padding=new Padding(20,12,16,10)};
        Controls.Add(box);
        void Add(Control child)=>box.Controls.Add(child);
        var heading=Note("沙巴克临时攻城");heading.Font=Theme.BannerName;Add(heading);
        Add(Note("当前区服  "+runtime));
        Add(Note("仅此一场，所有行会免报名。开战即可争夺皇宫，结束后正常变更归属和城主。"));
        var now=Theme.Ghost("立即开始");
        Add(Row(Note("开始时间"),begin,now,Note("时长（分钟）"),minutes));
        Add(Row(Note("结束时间"),end,Note("按服务器本地时间，可跨午夜")));
        reward.Items.AddRange(new object[]{"沿用服务端当前奖励","自定义本场奖励","本场不发道具"});
        Add(Row(Note("结算奖励"),reward));
        Add(Row(Note("城主道具 ID"),leader,Note("数量"),lc));
        Add(Row(Note("会员道具 ID"),member,Note("数量"),mc));
        Add(hints);Add(summary);
        Add(Note("服务器回执"));Add(status);
        var save=Theme.Ok("保存并启用");var cancel=Theme.Ghost("撤销预约");var close=Theme.Ghost("关闭");
        Add(Row(save,cancel,close));
        begin.Value=Round(DateTime.Now);end.Value=begin.Value.AddMinutes(10);
        existing=SiegePlan.Load(file);
        if(existing is {} p && p.End>SiegePlan.Epoch(DateTime.Now)){
            begin.Value=SiegePlan.Local(p.Start);end.Value=SiegePlan.Local(p.End);minutes.Value=(p.End-p.Start)/60;
            leader.Value=p.Leader;member.Value=p.Member;lc.Value=Math.Max(1,p.LeaderCount);mc.Value=Math.Max(1,p.MemberCount);
            reward.SelectedIndex=p.Mode;
        }else reward.SelectedIndex=0;
        begin.ValueChanged+=(_,_)=>Sync(false);
        minutes.ValueChanged+=(_,_)=>Sync(false);
        end.ValueChanged+=(_,_)=>Sync(true);
        now.Click+=(_,_)=>{begin.Value=Round(DateTime.Now);Sync(false);instant=true;};
        foreach(var n in new[]{leader,lc,member,mc})n.ValueChanged+=(_,_)=>Describe();
        reward.SelectedIndexChanged+=(_,_)=>Describe();
        save.Click+=(_,_)=>Guard(SavePlan);
        cancel.Click+=(_,_)=>Guard(CancelPlan);
        close.Click+=(_,_)=>Close();
        timer.Tick+=(_,_)=>RefreshStatus();
        Disposed+=(_,_)=>timer.Dispose();
        Describe();RefreshStatus();timer.Start();
    }
    static DateTime Round(DateTime d)=>new(d.Year,d.Month,d.Day,d.Hour,d.Minute,0,DateTimeKind.Local);
    void Guard(Action act){try{act();}catch(Exception ex){MessageBox.Show(this,ex.Message,"临时攻城",MessageBoxButtons.OK,MessageBoxIcon.Warning);}}
    void Sync(bool fromEnd){
        if(changing)return;
        instant=false;
        changing=true;
        try{
            if(fromEnd)minutes.Value=Math.Clamp((decimal)(Round(end.Value)-Round(begin.Value)).TotalMinutes,1,minutes.Maximum);
            else end.Value=Round(begin.Value).AddMinutes((int)minutes.Value);
        }finally{changing=false;}
    }
    void LoadCatalog(){
        if(items.Count>0)return;
        Encoding.RegisterProvider(CodePagesEncodingProvider.Instance);
        foreach(string table in new[]{"item.txt","item_armor.txt"}){
            var raw=File.ReadAllBytes(Path.Combine(Path.GetDirectoryName(file)!,"commonconfig","setting",table));
            string text;
            try{text=raw.AsSpan().StartsWith(new byte[]{255,254})?Encoding.Unicode.GetString(raw):new UTF8Encoding(false,true).GetString(raw);}
            catch(DecoderFallbackException){text=Encoding.GetEncoding(936).GetString(raw);}
            var rows=text.TrimStart('\uFEFF').Split('\n');
            var header=rows[0].TrimEnd('\r').Split('\t');
            int type=Array.IndexOf(header,"DurType"),dur=Array.IndexOf(header,"Dur");
            foreach(var row in rows.Skip(1)){
                var a=row.Split('\t');if(a.Length<2||!int.TryParse(a[0],out int id)||id<=0)continue;
                int limit=type>=0&&dur>=0&&type<a.Length&&dur<a.Length&&a[type]=="DURTYPE_STACK"&&int.TryParse(a[dur],out int max)?Math.Max(1,max):1;
                items[id]=(a[1],limit);
            }
        }
    }
    string Item(int id,int count,bool check){
        if(id==0)return "不发放";
        if(!items.TryGetValue(id,out var row)||count>row.Limit){
            string error=items.ContainsKey(id)?$"{row.Name} 单次最多 {row.Limit} 个":$"未找到道具 {id}";
            if(check)throw new InvalidDataException(error);return error;
        }
        return $"{row.Name} × {count}";
    }
    void Describe(){
        bool custom=reward.SelectedIndex==1;
        foreach(var n in new[]{leader,lc,member,mc})n.Enabled=custom;
        hints.Text=custom?"道具 ID 填 0 表示此类不发。城主只领城主奖励。背包不足或离线时通过邮件发放。":
            reward.SelectedIndex==0?"按游戏服当前加载的奖励结算，未配置的类别不发道具。":"只结算沙城归属和城主，本次不发道具。";
        summary.Text="";
        if(custom)try{LoadCatalog();summary.Text="城主  "+Item((int)leader.Value,(int)lc.Value,false)+"     会员  "+Item((int)member.Value,(int)mc.Value,false);}
        catch(Exception e){items.Clear();summary.Text=e.Message;}
    }
    void SavePlan(){
        int now=SiegePlan.Epoch(DateTime.Now),start=SiegePlan.Epoch(Round(begin.Value)),finish=SiegePlan.Epoch(Round(end.Value));
        if(!instant && start<=now-60)throw new InvalidOperationException("开始时间已经过去，请点「立即开始」或选择将来时间。");
        if(finish<=start || finish-start!=minutes.Value*60)throw new InvalidOperationException("请核对开始时间、时长和结束时间。");
        bool custom=reward.SelectedIndex==1;
        int a=custom?(int)leader.Value:0,b=custom?(int)member.Value:0;
        var plan=new SiegePlan(DateTime.UtcNow.Ticks,start,finish,reward.SelectedIndex,a,a==0?0:(int)lc.Value,b,b==0?0:(int)mc.Value);
        if(custom){LoadCatalog();Item(a,plan.LeaderCount,true);Item(b,plan.MemberCount,true);}
        string when=instant||start<=now?"确认后立即开战":$"{begin.Value:yyyy-MM-dd HH:mm} 至 {end.Value:yyyy-MM-dd HH:mm}";
        string confirm=$"{when}，共 {minutes.Value} 分钟。\n{reward.Text}  {summary.Text}\n本场会改变实际沙城归属。确认保存并启用？";
        if(MessageBox.Show(this,confirm,"确认临时攻城",MessageBoxButtons.YesNo,MessageBoxIcon.Question)!=DialogResult.Yes)return;
        now=SiegePlan.Epoch(DateTime.Now);
        if(instant || start<=now)plan=plan with{Start=now,End=checked(now+finish-start)};
        plan.Save(file,now,existing);existing=plan;instant=false;RefreshStatus();
    }
    void CancelPlan(){
        if(existing==null || existing.Start<=SiegePlan.Epoch(DateTime.Now))throw new InvalidOperationException("只能撤销尚未开始的预约。");
        using var gate=new FileStream(file+".lock",FileMode.OpenOrCreate,FileAccess.Write,FileShare.None);
        if(SiegePlan.Load(file)!=existing)throw new IOException("赛程已更改，请重新打开。");
        File.Delete(file);existing=null;RefreshStatus();
    }
    void RefreshStatus(){
        try{
            var f=File.ReadAllText(report).Split((char[]?)null,StringSplitOptions.RemoveEmptyEntries);
            if(f.Length!=6||f[0]!="WS1"||Math.Abs((long)SiegePlan.Epoch(DateTime.Now)-int.Parse(f[3]))>20)throw new IOException();
            if(existing!=null&&long.Parse(f[1])!=existing.Id){status.Text="已保存，等待本区游戏服读取。";return;}
            string info=f[2] switch{"0"=>"当前无临时赛程","1"=>"已预约，等待开战","2"=>"攻城进行中","3"=>"赛程已过期","4"=>"与正式场冲突，未开启","5"=>"奖励配置无效，未开启","6"=>"已结算",_=>"未知状态"};
            if(existing!=null)info+=$"  {SiegePlan.Local(existing.Start):MM-dd HH:mm:ss} 至 {SiegePlan.Local(existing.End):MM-dd HH:mm:ss}";
            status.Text=info+"  ·  "+SiegePlan.Local(int.Parse(f[3])).ToString("HH:mm:ss")+" 更新";
            if(reward.SelectedIndex==0)summary.Text="服务端默认   城主 "+(int.Parse(f[4])>0?"道具 "+f[4]:"未配置")+"    会员 "+(int.Parse(f[5])>0?"道具 "+f[5]:"未配置");
        }catch{status.Text=(existing==null?"":"已保存。")+"尚无有效回执，请确认本区游戏服已更新并运行。";}
    }
}

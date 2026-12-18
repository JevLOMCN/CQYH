using CqyhConsole.Core;
namespace CqyhConsole.Ui;
public sealed class DiagnosisForm:Form
{
    readonly ConsoleSettings settings;readonly ConsoleApp app;readonly DataGridView grid;readonly TextBox publicIp;readonly Label summary;
    List<DiagnosticIssue> issues=new();bool busy;
    public DiagnosisForm(ConsoleApp app,ConsoleSettings settings)
    {
        this.app=app;this.settings=settings;Text="环境和配置诊断 · "+settings.RuntimeRoot;Size=new Size(1280,780);MinimumSize=new Size(960,600);StartPosition=FormStartPosition.CenterParent;BackColor=Theme.Paper;
        var top=new FlowLayoutPanel{Dock=DockStyle.Top,AutoSize=true,Padding=new Padding(12),WrapContents=true};
        top.Controls.Add(new Label{Text="预期公网IPv4",AutoSize=true,Margin=new Padding(4,8,4,0)});publicIp=new TextBox{Text=EndpointConfig.Load(settings).PublicIp,Width=160};top.Controls.Add(publicIp);
        var scan=Theme.Ok("重新诊断");scan.Click+=async(_,_)=>await Scan();top.Controls.Add(scan);
        var repair=Theme.Ghost("备份并修复可确定的错误");repair.Click+=async(_,_)=>await Repair(issues.Where(x=>!x.Ok&&x.Fix!=null).ToList());top.Controls.Add(repair);
        summary=new Label{AutoSize=true,MaximumSize=new Size(1100,0),Text="逐项显示配置原因；一键修复只更改有明确预期值的配置，不杀进程、不清库、不替换程序。"};top.Controls.Add(summary);
        grid=Theme.Grid();grid.RowTemplate.Height=64;grid.DefaultCellStyle.WrapMode=DataGridViewTriState.True;
        foreach(var (name,width) in new[]{("检查项",190),("结果",65),("实际值",240),("预期值",210),("配置文件",280),("原因及修改方法",420)})grid.Columns.Add(Theme.Col(name,width));
        grid.Columns.Add(new DataGridViewButtonColumn{Name="fix",HeaderText="操作",Width=90});
        grid.CellContentClick+=async(_,e)=>{if(e.RowIndex<0||e.ColumnIndex<0)return;if(grid.Columns[e.ColumnIndex].Name=="fix")await Repair(new(){issues[e.RowIndex]});};
        Controls.Add(grid);Controls.Add(top);Shown+=async(_,_)=>await Scan();FormClosing+=(_,e)=>e.Cancel=busy;
    }
    async Task Scan()
    {
        if(busy)return;busy=true;summary.Text="正在读取文件与连接数据库，未修改任何配置…";
        try{
            var expectedIp=publicIp.Text.Trim();
            issues=await Task.Run(()=>EnvironmentDiagnosis.Scan(settings,expectedIp));grid.Rows.Clear();
            foreach(var r in issues){int i=grid.Rows.Add(r.Item,r.Ok?"通过":"未通过",r.Actual,r.Expected,r.File,r.Help,r.Ok||r.Fix==null?"—":"修复");if(!r.Ok){grid.Rows[i].DefaultCellStyle.ForeColor=Theme.Bad;grid.Rows[i].DefaultCellStyle.BackColor=Color.MistyRose;}}
            summary.Text=$"完成：{issues.Count(x=>x.Ok)}项通过，{issues.Count(x=>!x.Ok)}项未通过。红字列出原因及修改位置；修复前自动备份。";
        }catch(Exception e){summary.Text="诊断未完成："+e.Message;summary.ForeColor=Theme.Bad;}
        finally{busy=false;}
    }
    async Task Repair(List<DiagnosticIssue> selected)
    {
        if(busy)return;var fixes=selected.Where(x=>!x.Ok&&x.Fix!=null).ToList();if(fixes.Count==0)return;
        try{
            if(app.Runner.Busy)throw new Exception("请等待当前启停操作结束。");
            MysqlMaintenance.EnsureServicesStopped(settings);
            if(MessageBox.Show(this,"按当前页面的预期值修改以下配置并自动备份：\n"+string.Join("\n",fixes.Select(x=>x.Item))+"\n\n内部IP修复按单机部署处理；跨机数据库请勿使用统一修复。不会启动服务。","备份并修复",MessageBoxButtons.YesNo,MessageBoxIcon.Warning)!=DialogResult.Yes)return;
            foreach(var issue in fixes){issue.Fix!();app.AppendRun("诊断修复："+issue.Item+"；文件："+issue.File);}
            await Scan();app.RequestRefresh();
        }catch(Exception e){MessageBox.Show(this,e.Message,"修复未完成");}
    }
}

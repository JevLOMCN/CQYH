using CqyhConsole.Core;
namespace CqyhConsole.Ui;
public sealed class NewZoneForm:Form
{
    public string? CreatedRuntime {get;private set;}
    public NewZoneForm(ConsoleApp app)
    {
        Text="创建独立新区";Size=new Size(740,560);StartPosition=FormStartPosition.CenterParent;BackColor=Theme.Paper;
        var body=new FlowLayoutPanel{Dock=DockStyle.Fill,FlowDirection=FlowDirection.TopDown,WrapContents=false,Padding=new Padding(20),AutoScroll=true};Controls.Add(body);
        var hint=Theme.Hint("复制当前区的程序及玩法配置，创建全新空数据库；不复制旧玩家。需先正常停服及数据库。默认沿用标准端口，不支持同机多个区同时占用相同端口。");hint.MaximumSize=new Size(650,0);body.Controls.Add(hint);
        var name=Field(body,"新区名称","新区一区");var folder=Field(body,"独立新区目录（必须为空）",Path.Combine(Path.GetDirectoryName(app.Settings.RuntimeRoot)!,"new-zone"));
        var ip=Field(body,"新区公网IPv4",EndpointConfig.Load(app.Settings).PublicIp);
        body.Controls.Add(new Label{Text="开服日期",AutoSize=true});var date=new DateTimePicker{Format=DateTimePickerFormat.Short};body.Controls.Add(date);
        var status=new TextBox{Multiline=true,ReadOnly=true,Width=650,Height=110,ScrollBars=ScrollBars.Vertical};
        var create=Theme.Ok("创建并初始化空服");body.Controls.Add(create);body.Controls.Add(status);bool busy=false;
        FormClosing+=(_,e)=>{if(busy)e.Cancel=true;};
        create.Click+=async(_,_)=>{
            try{busy=true;create.Enabled=false;await NewZoneService.Create(app.Settings,folder.Text.Trim(),name.Text.Trim(),ip.Text.Trim(),date.Value,t=>{status.AppendText(t+Environment.NewLine);app.AppendRun(t);});CreatedRuntime=Path.Combine(ConsoleSettings.Normalize(folder.Text.Trim()),"runtime");busy=false;DialogResult=DialogResult.OK;}
            catch(Exception e){status.AppendText(e.Message);MessageBox.Show(this,e.Message,"新区未创建完成");}
            finally{busy=false;create.Enabled=true;}
        };
    }
    static TextBox Field(Control parent,string label,string value){parent.Controls.Add(new Label{Text=label,AutoSize=true});var box=new TextBox{Text=value,Width=650};parent.Controls.Add(box);return box;}
}

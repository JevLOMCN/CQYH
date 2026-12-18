using CqyhConsole.Core;
namespace CqyhConsole.Ui.Pages;
public sealed class WipePage:PageBase
{
 readonly Label state;readonly TextBox confirmName=new(){Width=300};
 readonly CheckBox wipeLog=new(){Text="同时清理日志数据",Checked=true,AutoSize=true};
 readonly CheckBox accounts=new(){Text="同时清理账号（不勾选则保留账号、清空角色）",AutoSize=true};
 readonly Button wipeBtn,checkBtn;
 readonly ComboBox source=new(){Width=350,DropDownStyle=ComboBoxStyle.DropDownList};
 readonly Label selected=new(){AutoSize=true,MaximumSize=new Size(940,0)};
 void ShowSource(){
  var db=MysqlMaintenance.MaintenanceDb(App.Settings,source.SelectedIndex);
  selected.Text=$"本次连接  {db.Account} @ {db.Host}:{db.Port}   ·   {db.RoleDb}";
 }
 bool busy;
 public WipePage(ConsoleApp app):base(app){
  Add(Theme.Hint("真实清档：先正常停游戏及账号服，仅MySQL可保持运行。先完整备份角色库、日志库和名字库，备份成功后才删除数据；保留表结构与版本、玩法配置。不会自动启动游戏。"));
  state=Add(new Label{AutoSize=true,MaximumSize=new Size(1000,0)});
  Add(new Label{Text="输入当前横幅的完整区名确认：",AutoSize=true});Add(confirmName);Add(wipeLog);Add(accounts);
  source.Items.AddRange(new object[]{"本区游戏数据库配置（默认）","数据库页保存的连接设置","本区管理员配置 mysql-admin.cnf"});
  source.SelectedIndex=0;source.SelectedIndexChanged+=(_,_)=>ShowSource();
  Add(source);Add(selected);ShowSource();
  var db=Theme.Ghost("只启动本区MySQL");db.Click+=async(_,_)=>{try{await App.Runner.RunAsync(LifecycleAction.StartDb);App.RequestRefresh();}catch(Exception e){MessageBox.Show(this,e.Message);}};
  wipeBtn=Theme.Danger("备份后清理新区数据");wipeBtn.Click+=async(_,_)=>await Wipe();checkBtn=Theme.Ok("只备份验证");
  checkBtn.Click+=async(_,_)=>{
   if(busy)return;
   try{
    busy=true;source.Enabled=checkBtn.Enabled=wipeBtn.Enabled=false;
    var path=await MysqlMaintenance.BackupOnly(App.Settings,wipeLog.Checked,source.SelectedIndex);
    MessageBox.Show(this,"已验证登录并生成备份，没有执行清档。\\n"+path,"备份成功",MessageBoxButtons.OK,MessageBoxIcon.Information);
   }catch(Exception e){MessageBox.Show(this,e.Message,"备份未完成，未清档",MessageBoxButtons.OK,MessageBoxIcon.Error);}
   finally{busy=false;source.Enabled=true;App.RequestRefresh();}
  };
  Add(ButtonRow(db,checkBtn,wipeBtn));
 }
 public override void Bind(RuntimeSnapshot s){var db=DbConfig.LoadGameDb(App.Settings);state.Text="当前区："+s.AreaName+"\n目录："+App.Settings.RuntimeRoot+"\n数据库："+db.Host+":"+db.Port+" / "+db.RoleDb+"；日志库："+db.LogDb+"\n备份目录：runtime/backups/wipe-时间";ShowSource();checkBtn.Enabled=wipeBtn.Enabled=!busy&&!App.Runner.Busy&&s.Phase==ZonePhase.Stop&&s.Error==null;}
 async Task Wipe(){
  try{
   if(App.Snapshot==null||confirmName.Text.Trim()!=App.Snapshot.AreaName)throw new Exception("确认区名与横幅不一致。");
   MysqlMaintenance.EnsureStopped(App.Settings);ShowSource();
   if(MessageBox.Show(this,selected.Text+"\\n将备份后清空本区角色、邮件、寄售、公会等运营数据"+(accounts.Checked?"及账号":"（保留账号）")+"。此操作不可用启动按钮撤销，恢复需导入备份。确认继续？","最终清档确认",MessageBoxButtons.YesNo,MessageBoxIcon.Warning)!=DialogResult.Yes)return;
   busy=true;source.Enabled=checkBtn.Enabled=wipeBtn.Enabled=false;var backup=await MysqlMaintenance.Wipe(App.Settings,wipeLog.Checked,accounts.Checked,source.SelectedIndex);
   state.Text="清档成功；完整备份："+backup;App.AppendRun("清档成功，备份："+backup);confirmName.Clear();
  }catch(Exception e){MessageBox.Show(this,e.Message,"清档未完成",MessageBoxButtons.OK,MessageBoxIcon.Error);}
  finally{busy=false;source.Enabled=true;App.RequestRefresh();}
 }
}

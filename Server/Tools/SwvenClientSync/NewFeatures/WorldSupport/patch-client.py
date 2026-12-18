from pathlib import Path
import shutil
a=Path(__file__).parent;root=Path(r'D:\login-dotnet8');backup=a/'support-before';backup.mkdir(exist_ok=True)
def change(name,pairs):
 p=root/name;target=backup/name;target.parent.mkdir(parents=True,exist_ok=True)
 if not target.exists():shutil.copy2(p,target)
 s=p.read_text('utf-8-sig')
 for before,after in pairs:
  assert s.count(before)==1,(name,before[:100],s.count(before));s=s.replace(before,after)
 p.write_text(s,encoding='utf8')
change('Wushuang.Launcher/src/SwvenCppAdapter.cs',[
 ('Action<string> log, CancellationToken ct)','Action<string> log, CancellationToken ct, string supportUrl = "")'),
 ('Profile = new { ClientDirectory = root, AccountEndpoint = accountServer.ToString(),','Profile = new { ClientDirectory = root, AccountEndpoint = accountServer.ToString(), SupportUrl = supportUrl,')])
change('Wushuang.Launcher/src/MainForm.cs',[('login.Account, login.Password, AppendLog, cts.Token);','login.Account, login.Password, AppendLog, cts.Token, ResolveLink("客服中心") ?? "");')])
change('SwvenAdapter/Runtime/SessionRequest.cs',[
 ('public string WindowTitle {get;set;}="";','public string WindowTitle {get;set;}="";\n public string SupportUrl {get;set;}="";'),
 ('_=ServerEndpoint.Parse(AccountEndpoint);_=ServerEndpoint.Parse(GameEndpoint);','_=ServerEndpoint.Parse(AccountEndpoint);_=ServerEndpoint.Parse(GameEndpoint);\n  SupportUrl=SupportUrlSettings.Normalize(SupportUrl);')])
change('SwvenAdapter/Runtime/Program.cs',[
 ('// Restore temporary entry settings even when bridge binding or injection fails.','plain=SupportUrlSettings.Apply(plain,launchProfile.SupportUrl);\nLog("本次 list 客服中心配置"+(string.IsNullOrEmpty(launchProfile.SupportUrl)?"未设置":"已写入本次 QURL")+"；不记录网址参数。");\n// Restore temporary entry settings even when bridge binding or injection fails.')])
change('SwvenAdapter/Runtime/SwvenGameplayCodec.cs',[
 ('case 192:Require(clear.Length==3&&clear[2]<=2,"Pet mode request");target=190;break;',
 'case 192:Require(clear.Length==3&&clear[2]<=2,"Pet mode request");target=190;break;\n        case 200:Require(clear.Length==10&&U32(clear,2)<=11&&U32(clear,6)<=2,"Equipment remake type/recipe");target=198;break;')])
shutil.copy2(a/'SupportUrlSettings.cs',root/'SwvenAdapter/Runtime/SupportUrlSettings.cs')
print('Applied support URL plumbing and remake200->198 source; not deployed')

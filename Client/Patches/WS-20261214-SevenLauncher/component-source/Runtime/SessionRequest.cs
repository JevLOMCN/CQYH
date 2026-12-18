using Wushuang.Launcher.Core;

// GUI -> child process stdin only. Never command-line arguments or a disk file.
sealed record SessionRequest(string Account,string Password,LauncherProfile Profile);
sealed record LauncherProfile {
 public string ClientDirectory {get;set;}="";
 public string AccountEndpoint {get;set;}="127.0.0.1:8011";
 public string GameEndpoint {get;set;}="10.0.144.46:18701";
 public string RegionName {get;set;}="C++本地区";
 public string WindowTitle {get;set;}="";
 public string SupportUrl {get;set;}="";
 public string RechargeUrl {get;set;}="";
 public void Validate(){
  _=ServerEndpoint.Parse(AccountEndpoint);_=ServerEndpoint.Parse(GameEndpoint);
  SupportUrl=SupportUrlSettings.Normalize(SupportUrl);
  RechargeUrl=RechargeUrlSettings.Normalize(RechargeUrl);
  if(WindowTitle.Length>128||WindowTitle.Any(char.IsControl))throw new ArgumentException("区服窗口标题无效。");
  if(string.IsNullOrWhiteSpace(RegionName)||RegionName.Length>32||RegionName.Any(c=>char.IsControl(c)||"/\\\",=".Contains(c)))throw new ArgumentException("区服名称不能包含控制字符、逗号、斜杠或引号。");
 }
 public static string FindClient(string start){
  for(var p=new DirectoryInfo(Path.GetFullPath(start));p is not null;p=p.Parent)
   if(File.Exists(Path.Combine(p.FullName,"Binaries","Win64","MMOGame-Win64-Shipping.exe")))return p.FullName;
  return "";
 }
}

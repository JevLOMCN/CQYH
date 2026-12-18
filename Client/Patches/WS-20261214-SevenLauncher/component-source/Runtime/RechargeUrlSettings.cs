using System.Text.RegularExpressions;

static class RechargeUrlSettings
{
 // Shipping's two recharge entry points each select an ordinary/WeGame key.
 // Writing every variant also clears any old third-party fallback when empty.
 internal static readonly string[] Keys = {
  "urlRechargeYuanBao", "urlRechargeYuanBao2",
  "urlRechargeYuanBaoWeGame", "urlRechargeYuanBao2WeGame"
 };

 internal static string Normalize(string? value)
 {
  if(string.IsNullOrWhiteSpace(value)) return "";
  if(value.Length>2048 || value.Any(c=>char.IsControl(c)||c=='"') ||
   !Uri.TryCreate(value.Trim(),UriKind.Absolute,out var uri) ||
   uri.Scheme is not ("http" or "https") || string.IsNullOrEmpty(uri.Host) ||
   !string.IsNullOrEmpty(uri.UserInfo))
   throw new ArgumentException("游戏充值地址必须是有效的 HTTP(S) 网址，不能包含账号、控制字符或引号。");
  return uri.AbsoluteUri;
 }

 internal static string Apply(string ini,string? value)
 {
  var url=Normalize(value);
  string newline=ini.Contains("\r\n")?"\r\n":"\n";
  var headers=Regex.Matches(ini,@"(?m)^[ \t]*\[([^\]\r\n]+)\][ \t]*\r?$");
  bool found=false;
  for(int index=headers.Count-1;index>=0;--index)
  {
   var header=headers[index];
   if(!header.Groups[1].Value.Trim().Equals("QURL",StringComparison.OrdinalIgnoreCase)) continue;
   found=true;
   int begin=header.Index+header.Length,end=index+1<headers.Count?headers[index+1].Index:ini.Length;
   string section=ini[begin..end];
   foreach(string key in Keys)
   {
    bool first=true;
    var expression=new Regex(@"(?mi)^[ \t]*"+Regex.Escape(key)+@"[ \t]*=.*?\r?$");
    if(expression.IsMatch(section))
     section=expression.Replace(section,m=>{if(!first)return m.Value.EndsWith('\r')?"\r":"";first=false;return key+"="+url+(m.Value.EndsWith('\r')?"\r":"");});
    else
     section=section.TrimEnd('\r','\n')+newline+key+"="+url+newline;
   }
   ini=ini[..begin]+section+ini[end..];
  }
  if(!found)
   ini=ini.TrimEnd('\r','\n')+newline+"[QURL]"+newline+string.Join(newline,Keys.Select(key=>key+"="+url))+newline;
  return ini;
 }
}

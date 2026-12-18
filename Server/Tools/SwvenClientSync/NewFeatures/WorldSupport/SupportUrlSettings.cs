using System.Text.RegularExpressions;
static class SupportUrlSettings
{
 internal static string Normalize(string? value){
  if(string.IsNullOrWhiteSpace(value))return "";
  if(value.Length>2048||value.Any(c=>char.IsControl(c)||c=='"')||
   !Uri.TryCreate(value.Trim(),UriKind.Absolute,out var uri)||uri.Scheme is not ("http" or "https")||
   string.IsNullOrEmpty(uri.Host)||!string.IsNullOrEmpty(uri.UserInfo))
   throw new ArgumentException("客服中心地址必须是有效的 HTTP(S) 网址，不能包含账号、控制字符或引号。");
  return uri.AbsoluteUri;
 }
 internal static string Apply(string ini,string? value){
  var url=Normalize(value);string newline=ini.Contains("\r\n")?"\r\n":"\n";
  var match=Regex.Match(ini,@"(?m)^\[QURL\][ \t]*\r?$");
  if(!match.Success)return ini.TrimEnd('\r','\n')+newline+"[QURL]"+newline+"caihongService="+url+newline;
  int begin=match.Index+match.Length;var next=Regex.Match(ini[begin..],@"(?m)^\[");int end=next.Success?begin+next.Index:ini.Length;
  var section=ini[begin..end];var key=new Regex(@"(?m)^caihongService[ \t]*=.*?\r?$");
  if(key.IsMatch(section)){bool first=true;section=key.Replace(section,m=>{if(!first)return "";first=false;return "caihongService="+url+(m.Value.EndsWith('\r')?"\r":"");});}
  else section=section.TrimEnd('\r','\n')+newline+"caihongService="+url+newline;
  return ini[..begin]+section+ini[end..];
 }
}

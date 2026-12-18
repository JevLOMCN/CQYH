using Microsoft.Extensions.Configuration;
using System.Text;
namespace AccountServer;
public sealed class Realm
{
    public string Id { get; set; }="";
    public string Region { get; set; }="";
    public string Name { get; set; }="";
    public string Endpoint { get; set; }="";
    public string WsEndpoint { get; set; }="";
    public int AreaId { get; set; }=1;
    public int GroupId { get; set; }=1;
    public bool Enabled { get; set; }=true;
    public string ConnectionString { get; set; }="";
    public string BackendKey { get; set; }="";
    public string GameAuthConfigPath { get; set; }="";
}
public sealed class ServerCatalog
{
    public IReadOnlyList<Realm> Realms { get; }
    public ServerCatalog(IConfiguration config)
    {
        var realms=config.GetSection("Servers").Get<List<Realm>>() ?? [];
        if(realms.Count==0) throw new InvalidOperationException("Servers 配置不能为空");
        foreach(var r in realms) {
            if(string.IsNullOrWhiteSpace(r.Id) || r.AreaId is <1 or >1023 || r.GroupId is <0 or >31
                || string.IsNullOrWhiteSpace(r.ConnectionString) || r.BackendKey.Length<32
                || new[]{r.Id,r.Name,r.Region,r.Endpoint}.Any(s=>s.IndexOfAny(['|','/','\r','\n'])>=0))
                throw new InvalidOperationException("区服配置无效（标识、路由、数据库、后端密钥）");
            var p=r.Endpoint.Split(':');
            if(p.Length!=2 || !int.TryParse(p[1],out var port) || port is <1 or >65535)
                throw new InvalidOperationException("区服 Endpoint 无效");
        }
        if(realms.Select(r=>r.Id).Distinct(StringComparer.OrdinalIgnoreCase).Count()!=realms.Count
            || realms.Select(r=>(r.AreaId,r.GroupId)).Distinct().Count()!=realms.Count
            || realms.Select(r=>r.Endpoint).Distinct(StringComparer.OrdinalIgnoreCase).Count()!=realms.Count)
            throw new InvalidOperationException("区服标识、地址或 AreaId/GroupId 重复");
        Realms=realms;
    }
    public Realm? Find(string idOrEndpoint)=>Realms.FirstOrDefault(r=>r.Enabled &&
        (r.Id.Equals(idOrEndpoint,StringComparison.OrdinalIgnoreCase)||r.Endpoint.Equals(idOrEndpoint,StringComparison.OrdinalIgnoreCase)));
    public Realm? FindWs(string endpoint)=>Realms.FirstOrDefault(r=>r.Enabled &&
        (r.WsEndpoint.Length == 0 ? r.Endpoint : r.WsEndpoint).Equals(endpoint,StringComparison.OrdinalIgnoreCase));
    public Realm? Find(int area,int group)=>Realms.FirstOrDefault(r=>r.Enabled && r.AreaId==area && r.GroupId==group);
    public string PublicList(string accountEndpoint,IConfiguration config)
    {
        var text=new StringBuilder("; 账号服 Servers 配置生成，修改后重启账号服\n[登录设置]\nAccountSrvHost=")
            .Append(accountEndpoint).AppendLine("\n\n[服务器列表]");
        foreach(var r in Realms.Where(r=>r.Enabled))
            text.AppendLine($"{r.Region}|{r.Id}|{r.Name}|{r.Endpoint}|65280|0||{r.AreaId}|{r.GroupId}|true");
        text.AppendLine("\n[更新列表]");
        foreach(var update in config.GetSection("PublicUpdates").Get<string[]>()??[]) text.AppendLine(update);
        text.AppendLine("\n[链接信息]");
        foreach(var link in config.GetSection("PublicLinks").GetChildren()) text.AppendLine($"{link.Key}={link.Value}");
        return text.ToString();
    }
}

using System.Net;
using System.Security.Cryptography;
using System.Text;
using Microsoft.Extensions.Logging;
namespace AccountServer;
public sealed class BackendApi(ServerCatalog catalog,TicketStore tickets,WsTicketStore wsTickets,ILogger log)
{
    public async Task RunAsync(string prefix,CancellationToken ct)
    {
        var uri=new Uri(prefix);
        if(!IPAddress.TryParse(uri.Host,out var ip)||!IPAddress.IsLoopback(ip))
            throw new InvalidOperationException("BackendListen 必须监听回环地址，远程游戏服使用受保护隧道");
        using var listener=new HttpListener();
        listener.Prefixes.Add(prefix.TrimEnd('/')+"/");listener.Start();
        log.LogInformation("游戏认证后端监听 {Endpoint}",prefix);
        using var registration=ct.Register(listener.Close);
        while(!ct.IsCancellationRequested) {
            HttpListenerContext context;
            try {context=await listener.GetContextAsync().WaitAsync(ct);}
            catch(Exception) when(ct.IsCancellationRequested) {break;}
            _=HandleAsync(context,ct);
        }
    }
    private async Task HandleAsync(HttpListenerContext ctx,CancellationToken stop)
    {
        using var timeout=CancellationTokenSource.CreateLinkedTokenSource(stop);
        timeout.CancelAfter(TimeSpan.FromSeconds(5));var ct=timeout.Token;
        try {
            if(ctx.Request.HttpMethod!="POST"||ctx.Request.ContentLength64 is <1 or >4096)
            {await Reply(ctx,400,"DENY",ct);return;}
            using var reader=new StreamReader(ctx.Request.InputStream,Encoding.UTF8);
            var text=await reader.ReadToEndAsync(ct);
            if(text.Length>4096){await Reply(ctx,400,"DENY",ct);return;}
            var fields=new Dictionary<string,string>(StringComparer.Ordinal);
            foreach(var pair in text.Split('&')) {
                var p=pair.Split('=',2);
                if(p.Length!=2||!fields.TryAdd(WebUtility.UrlDecode(p[0]),WebUtility.UrlDecode(p[1])))
                {await Reply(ctx,400,"DENY",ct);return;}
            }
            string Get(string key)=>fields.GetValueOrDefault(key,"");
            if(!int.TryParse(Get("area"),out var area)||!int.TryParse(Get("group"),out var group))
            {await Reply(ctx,400,"DENY",ct);return;}
            var realm=catalog.Find(area,group);var key=ctx.Request.Headers["X-Backend-Key"]??"";
            if(realm is null||!CryptographicOperations.FixedTimeEquals(Encoding.UTF8.GetBytes(key),Encoding.UTF8.GetBytes(realm.BackendKey)))
            {await Reply(ctx,403,"DENY",ct);return;}
            if(ctx.Request.Url!.AbsolutePath=="/ws/consume") {
                var ok=wsTickets.TryConsume(Get("ticket"),realm.Id,Get("session"),out var resolvedUser);
                await Reply(ctx,ok?200:401,ok?"OK\t"+resolvedUser:"DENY",ct);
                return;
            }
            var user=Get("user").Trim().ToLowerInvariant();var session=Get("session");
            if(user.Length is <1 or >32||session.Length is <1 or >80)
            {await Reply(ctx,400,"DENY",ct);return;}
            if(ctx.Request.Url!.AbsolutePath=="/authorize") {
                if(!await new AccountRepository(realm.ConnectionString).ValidateAsync(user,Get("password"),ct))
                {await Reply(ctx,401,"DENY",ct);return;}
                await Reply(ctx,200,tickets.Issue(user,realm.Id,session),ct);
            } else if(ctx.Request.Url.AbsolutePath=="/consume") {
                var ok=tickets.Consume(Get("ticket"),user,realm.Id,session);
                await Reply(ctx,ok?200:401,ok?"OK":"DENY",ct);
            } else await Reply(ctx,404,"DENY",ct);
        } catch(Exception ex) {
            log.LogWarning("认证后端请求失败，类型 {Type}",ex.GetType().Name);
            try {await Reply(ctx,503,"DENY",CancellationToken.None);}catch{}
        } finally {ctx.Response.Close();}
    }
    private static async Task Reply(HttpListenerContext ctx,int status,string text,CancellationToken ct)
    {
        var bytes=Encoding.UTF8.GetBytes(text);ctx.Response.StatusCode=status;
        ctx.Response.ContentType="text/plain; charset=utf-8";ctx.Response.ContentLength64=bytes.Length;
        await ctx.Response.OutputStream.WriteAsync(bytes,ct);
    }
}

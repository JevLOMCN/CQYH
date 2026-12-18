namespace Wushuang.Launcher.Core;



public sealed class GameServer

{

    public GameServer(

        string group,

        string name,

        string displayName,

        ServerEndpoint endpoint,

        int areaId = 1,

        int serverGroup = 1,

        int? hookPort = null,

        int? ticketPort = null)

    {

        Group = group;

        Name = name;

        DisplayName = displayName;

        Endpoint = endpoint;

        AreaId = areaId;

        ServerGroup = serverGroup;



        var gamePort = endpoint.Port;

        HookPort = hookPort ?? gamePort;

        TicketPort = ticketPort ?? InferTicketPort(gamePort);

    }



    public int AreaId { get; }

    public int ServerGroup { get; }

    public string Group { get; }

    public string Name { get; }

    public string DisplayName { get; }

    public ServerEndpoint Endpoint { get; }



    /// <summary>MSHOOK_AFD_TARGET_PORT；默认同 list 游戏端口，可与票据端口分化（如雪月夜神 gate 8702）。</summary>

    public int HookPort { get; }



    /// <summary>8011 索取票据时 endpoint 端口；默认同游戏端口，gate=8702 时自动用 8701。</summary>

    public int TicketPort { get; }



    public ServerEndpoint TicketEndpoint => new(Endpoint.Host, TicketPort);



    public override string ToString() => DisplayName;



    internal static int InferTicketPort(int gamePort) =>

        gamePort == 8702 ? 8701 : gamePort;

}

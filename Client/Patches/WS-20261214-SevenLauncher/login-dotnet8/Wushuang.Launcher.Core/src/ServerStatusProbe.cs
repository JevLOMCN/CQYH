namespace Wushuang.Launcher.Core;

public static class ServerStatusProbe
{
    /// <summary>
    /// 探测区服是否在线。真端（如 :8701）直接连游戏端口；
    /// 不再使用「游戏端口+1」的插件状态口（本机栈通常未开，会误报关闭）。
    /// </summary>
    public static ServerEndpoint GetEndpoint(ServerEndpoint gameEndpoint)
    {
        ArgumentNullException.ThrowIfNull(gameEndpoint);
        return gameEndpoint;
    }
}

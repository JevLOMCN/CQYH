using System.Text;

using System.Text.RegularExpressions;



namespace Wushuang.Launcher.Core;



/// <summary>

/// 拼装 Win64 启动命令行。默认对齐第三方 CEF Launcher 成功进门形态（非雪月夜神 / 非 zcode -sdo 链）。

/// </summary>

internal static class SwvenZcodeLaunchArgs

{

    private const int PenaltyPort = 8888;

    private const string DefaultTicket = "TESTLOCAL";



    private static readonly Regex StartChunk =

        new(@"-start=[A-Za-z0-9+/=]+", RegexOptions.CultureInvariant);



    public static string Build(string argsTemplate, GameServer server, string gameTicket) =>

        Build(argsTemplate, server, gameTicket, useCefThirdPartyShape: true);



    public static string Build(

        string argsTemplate,

        GameServer server,

        string gameTicket,

        bool useCefThirdPartyShape)

    {

        var host = server.Endpoint.Host;

        var port = server.Endpoint.Port;

        var area = server.AreaId;

        var group = server.ServerGroup;

        var display = server.DisplayName.Trim();

        if (display.Length == 0)

            display = server.Name.Trim();



        var ticket = string.IsNullOrWhiteSpace(gameTicket) ? DefaultTicket : gameTicket.Trim();

        var starts = StartChunk.Matches(argsTemplate).Select(m => m.Value).Take(2).ToList();

        if (starts.Count < 2)

            throw new InvalidDataException("launcher.ini args 须包含两个 -start= 令牌。");



        var sb = new StringBuilder();

        if (useCefThirdPartyShape)

        {

            sb.Append($"-wegame={area},{group},{host},{PenaltyPort},{host},{port},{display}");

            sb.Append(' ').Append(starts[0]);

            sb.Append(' ').Append(starts[1]);

            sb.Append($" /ip:{host} /port:{port} /ticket:{ticket} /AreaName:{display}");

        }

        else

        {

            sb.Append($"-wegame={area},{group},127.0.0.1,{PenaltyPort},{host},{port},{display}");

            sb.Append(' ').Append(starts[0]);

            sb.Append(' ').Append(starts[1]);

            sb.Append(" -sdo -dx11");

            sb.Append($" -ip={area},{group},{host},{port},{host},{port},{display}");

            sb.Append($" /ip:{host} /port:{port} /ticket:{ticket} /AreaName:{display}");

        }



        return sb.ToString().Trim();

    }

}

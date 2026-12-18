using System.ComponentModel;
using System.Net.Sockets;
using Wushuang.Launcher.Core;

namespace Wushuang.Launcher;

// Stable codes survive publishing. Neither paths nor process output reach the UI.
internal enum LaunchStep { Check=10, Realm, Credentials, Cache, Resources, Session, Path, Menu, Process, Login, Profile, Window }
internal enum LaunchIssue { Unknown, Refused, Account, Ticket, Version, Access, Busy, Space, Timeout, Lost, Profile, Missing, Format, Network, StartupBusy, WindowLimit }

internal sealed class SessionFailure(LaunchIssue issue) : IOException
{
    public LaunchIssue Issue { get; } = issue;
}

internal sealed class LaunchStatus
{
    public volatile LaunchStep Step = LaunchStep.Check;

    public static LaunchIssue Classify(string text)
    {
        bool Has(string marker) => text.Contains(marker, StringComparison.OrdinalIgnoreCase);
        if (text.TrimEnd().EndsWith("Authentication rejected: 1281", StringComparison.Ordinal)) return LaunchIssue.Refused;
        if (Has("Authentication rejected:")) return LaunchIssue.Account;
        if (Has("must issue a real 32-hex ticket") || Has("ticket rejected")) return LaunchIssue.Ticket;
        if (Has("Exact native crypto build required")) return LaunchIssue.Version;
        if (Has("Unexpected user profile format")) return LaunchIssue.Profile;
        if (Has("账号或密码格式不正确")) return LaunchIssue.Format;
        if (Has("拒绝访问") || Has("access is denied") || Has("is denied.")) return LaunchIssue.Access;
        if (Has("另一个游戏窗口正在启动")) return LaunchIssue.StartupBusy;
        if (Has("最多只能登录两个账号")) return LaunchIssue.WindowLimit;
        if (Has("另一个进程") || Has("used by another process") || Has("请先退出游戏") || Has("请关闭游戏")) return LaunchIssue.Busy;
        if (Has("磁盘空间不足") || Has("not enough space")) return LaunchIssue.Space;
        if (Has("timed out") || Has("超时")) return LaunchIssue.Timeout;
        if (Has("actively refused") || Has("积极拒绝") || Has("无法连接") || Has("拒绝连接") || Has("远程主机强迫关闭") || Has("forcibly closed")) return LaunchIssue.Network;
        return LaunchIssue.Unknown;
    }

    public string Explain(Exception error)
    {
        var step = Step;
        var issue = error switch
        {
            SessionFailure x => x.Issue,
            TimeoutException or OperationCanceledException => LaunchIssue.Timeout,
            UnauthorizedAccessException => LaunchIssue.Access,
            SocketException or HttpRequestException => LaunchIssue.Network,
            FileNotFoundException or DirectoryNotFoundException => LaunchIssue.Missing,
            ArgumentException when step == LaunchStep.Credentials => LaunchIssue.Format,
            _ => Classify(error.Message)
        };
        var win = error is Win32Exception ex ? ex.NativeErrorCode : error.HResult & 0xffff;
        if (error is IOException or Win32Exception && error is not SessionFailure)
            issue = win switch { 5 => LaunchIssue.Access, 32 or 33 => LaunchIssue.Busy, 39 or 112 => LaunchIssue.Space, 2 or 3 => LaunchIssue.Missing, _ => issue };
        var hint = issue switch
        {
            LaunchIssue.Account or LaunchIssue.Refused => "账号服务未通过本次登录。请核对账号、密码和区服后重试。",
            LaunchIssue.Ticket => "未取得区服登录凭证。请刷新区服后重新登录。",
            LaunchIssue.Network => "无法连接服务。请检查网络后刷新区服，若多人同时遇到请联系服主。",
            LaunchIssue.Format => "请检查账号和密码，不能包含斜杠或控制字符，长度不能超过 128 个字符。",
            LaunchIssue.Version => "游戏运行文件版本不匹配，请使用配套的七职业客户端。",
            LaunchIssue.Access when step is LaunchStep.Cache or LaunchStep.Session => "无法读写本机用户缓存。请确认当前 Windows 用户有本地应用数据目录的读写权限。",
            LaunchIssue.Access => "没有文件访问权限。请检查游戏目录和用户文档的读写权限。",
            LaunchIssue.StartupBusy => "第一个游戏窗口还在启动。请等它进入角色选择界面，再用另一个账号登录，无需关闭第一个窗口。",
            LaunchIssue.WindowLimit => "已打开两个游戏窗口。请先退出其中一个，再登录其他账号。",
            LaunchIssue.Busy => "游戏文件正在使用。请先退出所有游戏窗口，再打开一个登录器重试。",
            LaunchIssue.Space => "磁盘空间不足，请清理系统盘和游戏所在磁盘后重试。",
            LaunchIssue.Timeout => "启动等待超时。请稍后刷新区服再试，避免重复启动。",
            LaunchIssue.Profile => "无法读取游戏用户配置，请联系客服检查配置格式，不要删除存档。",
            LaunchIssue.Missing when step is LaunchStep.Cache or LaunchStep.Session or LaunchStep.Process => "登录器组件缺失。请重新获取完整登录器。",
            LaunchIssue.Missing => "找不到所需的客户端文件，请使用配套客户端修复缺失文件。",
            _ when error.Message == GameInstanceLimit.LimitMessage => GameInstanceLimit.LimitMessage,
            _ when error.Message.StartsWith("已保留原配置", StringComparison.Ordinal) => "已取消配置修复，原文件保留。请确认客户端版本。",
            _ => step switch
            {
                LaunchStep.Realm => "账号服务配置不可用，请刷新区服或联系服主。",
                LaunchStep.Cache => "登录器组件校验失败，请重新获取完整登录器。",
                LaunchStep.Resources => "客户端资源校验未通过，请核对七职业客户端版本后修复。",
                LaunchStep.Menu => "客服菜单同步失败，请联系服主检查客服地址和配套的 00045.pak。",
                LaunchStep.Path => "无法准备客户端目录，请确认当前用户可以访问游戏文件夹。",
                LaunchStep.Login => "登录准备未完成。若刚启动了其他窗口，请等它进入选角后再试。仍失败请提供反馈编号。",
                LaunchStep.Profile => "账号认证已通过，但游戏未能启动。请联系客服检查本机游戏配置。",
                LaunchStep.Window => "无法确认游戏窗口状态，请先检查游戏是否已打开。",
                _ => "游戏启动未完成，请将下方编号发给客服。"
            }
        };
        return $"{hint}\r\n\r\n反馈编号 L{(int)step:D2}-{(int)issue:D2}";
    }
}

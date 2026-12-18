# WsAccountServer

独立的无双账号协议网关，复用现有账号数据库，不修改 `D:\AccountServer`。支持登录器输入账号密码、申请短票据、原生1.05认证与注册。它不生成HTTP区服列表，也不发送未鉴权UDP门票。

## 编译和测试

```powershell
dotnet restore .\WsAccountServer.csproj --packages "$env:USERPROFILE\.nuget\packages" -p:NuGetAudit=false
dotnet build .\WsAccountServer.csproj -c Release --no-restore
dotnet .\bin\Release\net8.0\WsAccountServer.dll --self-test
```

自测只使用内存账号仓库与随机本机端口，不创建真实SQL账号。覆盖正确/错误凭据、定长适配、过期、重放、错区、并发消费、1280/1286/1296实际TCP往返、私有HTTP密钥和native消费接口。

## 启动

从 `appsettings.example.json` 建立**仓库外**的运行配置并填写私有连接串/密钥；也可以只读复用现有账号服配置。实际密码与BackendKey不得入库。

```powershell
D:\1.05\server-runtime\ws-account-server\WsAccountServer.exe --config D:\AccountServer\appsettings.json --ws-endpoint local1=10.0.144.46:18701 --listen-alias 127.0.0.1:8001
```

以上命令会读取原配置的主Listen（目前8011）和BackendListen（目前127.0.0.1:8012）。`--ws-endpoint` 仅在内存中为指定Realm映射无双GT端点，不改原配置Endpoint8701；可改为在独立配置的该Realm里填写 `WsEndpoint`。`--listen-alias` 增加同进程账号监听入口；两个入口共用同一票据仓库。

当前所给单机登录器内嵌账号服为127.0.0.1:8001、list为127.0.0.1:8080/http/list.txt；其实际程序集未将list中AccountSrvHost覆盖到认证设置，故保留8001别名。HTTP区服行应由HTTP管理员指向无双18701，原生Balance8701继续服务原1.05客户端。启动前确认端口未被其它账号服占用。

程序不会写出GameAuthConfigPath、不会改原JSON、不会重建list。停止时使用Ctrl+C；未消费票据在进程退出后失效。

## 公共登录器协议

普通包：LE ushort消息号、LE ushort总长（含4字节头）、UTF-8正文。

- 1280：`account/password/uuid`。成功回复1280空正文；失败1281。账号只接受1–32位ASCII字母/数字/下划线，规范化为小写。
- 1286：`selectedGameEndpoint/0/0`。仅在已认证连接上处理；成功回复1286与32位大写十六进制票据，失败1287。
- 1296：固定2字节心跳；无需回包。
- 1282：保留原八段注册协议，成功回复固定2字节1282，失败1283。注册使用独立连接。

1280没有区服字段，因此对每个启用Realm的账号仓库校验凭据，只保存匹配Realm集合，不保存密码；1286必须选择该集合内的WsEndpoint。账号连接关闭/重新认证会撤销该连接未消费的票据。业务票据与客户端启动授权环境变量是不同机制。

## C++ GT私有票据消费接口

```
POST http://127.0.0.1:8012/ws/consume
X-Backend-Key: <对应Realm.BackendKey>
Content-Type: application/x-www-form-urlencoded

area=1&group=1&session=<本次GT会话标识>&ticket=<32位票据>
```

成功HTTP200，正文精确为 `OK\t<规范账号>`，这里`\t`是一字节TAB，无尾换行。失败401 `DENY`；未配置区服或错误后端密钥403 `DENY`；非法HTTP请求400。必须按HTTP状态判断，不能只解析正文。GT session需1–80个可打印非空格ASCII字符。

票据绑定认证连接及Realm，有效期 `WsTicketTtlSeconds` 默认300秒、可配置1–300秒。消费采用原子删除，重放或并发第二次消费失败；错区请求不会消耗本来有效票据。私有API仅允许回环绑定，每Realm独立BackendKey；不要把该接口暴露到公网。

## 原生1.05兼容

保留原有 `/authorize`、`/consume` HTTP行为：原生票据64hex，绑定user、realm与session。它们与32hex客户端票据分开存储，互不可用。`TicketTtlSeconds`控制原生票据，`WsTicketTtlSeconds`控制无双票据。现有数据库 `user` 表布局与密码校验规则沿用AccountRepository。公开服务不记录密码、票据或后端密钥。


## 七职业显示的只读握手（显式启用）

固定无双客户端的创角DLL默认隐藏新增职业，须收到`CQYHRC`能力握手后显示。这不是插件玩法迁移：账号服不执行会员、升级、道具、幻翼或任何插件RPC。

在原命令末尾加`--class-availability`才开启；不带该参数时不创建监听器。对每个启用Realm，按WsEndpoint（无值时Endpoint）的本机literal IP和端口+1监听；例如`10.0.144.46:18701`对应`10.0.144.46:18702`。主机须为本机IP或localhost，不做DNS解析/公网地址代绑定；游戏端口65535没有有效+1，会明确拒绝启动。

严格协议：请求LE ushort **payload长度6**，随后精确ASCII `CQYHRC`；响应LE ushort **payload长度2**，随后`01 01`，然后关闭。它不是账号协议的“含header总长度”，也不是游戏协议XOR封包。只接受这一个请求；其它魔数、长度或RPC直接关闭，不发送业务数据、不调用数据库。

所有监听器共享32个并发会话槽，帧前缀上限512，每会话完整读写2秒deadline，支持TCP分片；超限连接直接关闭。Ctrl+C会停止accept并取消/排空不完整会话。来源IP/账号/票据均不在这个固定布尔能力响应中。

`--self-test`新增真实随机回环端口检查：分片、精确回复及关闭、RPC拒绝、513/0长度拒绝、2秒超时、32连接上限/第33拒绝、CTS正常排空。它不打开实际18702，不启动游戏或使用真实SQL。

修改源码或编译候选不会更新已运行账号进程。须正常停服/停账号后替换账号发布目录，再用新的WsRuntime脚本启动；不要边运行边覆盖exe。可先发布到仓库外全新候选目录核验，再由统一部署步骤更新运行版。

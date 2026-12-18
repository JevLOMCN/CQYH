# 无双单机登录器同步改造

实际源工程：`D:\WSCY\CQYH_无双\login-dotnet8`。本目录保存可审查的公开代码快照、无秘密构建模板、测试和构建脚本。没有复制真实LauncherBuild.props、ClientKey/ListKey、记住的密码、客户端资源密钥表、bin/obj或UI资源包。SourceSnapshot用于审查已应用的改动，不会自动覆盖后续同事修改。

## 已修改行为

- 账号密码输入和注册保留；列表的AccountSrvHost在加载成功后覆盖内嵌认证备用地址。
- 内嵌列表地址固定为本机8080/http/list.txt，账号备用地址8011。
- 默认选择登录器旁边的配套Win64 Shipping客户端，忽略已经失效的旧C盘客户端路径。
- 区服状态不再“连接插件端口gamePort+1即标绿”。在游戏端口发送1013，读取1014版本化状态，区分初始化、正常、维护、已连接但状态未知、离线。
- 状态未知、初始化、维护、离线不允许开始登录；检测不禁用账号密码文本框。注册不依赖游戏Ready状态。
- 点击开始时再查询一次状态，防止依赖过时缓存。
- 密码注册规则与账号服一致：6–18位非空格ASCII。

## 状态ABI

请求为固定2字节LE ushort 1013。回复固定8字节：LE ushort 1014、byte版本1、byte状态0初始化/1就绪/2维护、LE uint32 ActiveSessions。ActiveSessions为连接数，不当作在线角色人数。未收到正确协议回复仅显示状态未知，不按TCP连接成功伪造就绪。

## 构建和测试

原工程的私有LauncherBuild.props保持在外部源码目录，由构建自动读取。模板LauncherBuild.example.props只说明需要的公开元数据与私有键占位符。

```powershell
.\Build-WsLauncher.ps1

dotnet restore .\Tests\WsLauncher.Tests.csproj --packages "$env:USERPROFILE\.nuget\packages" -p:NuGetAudit=false
dotnet run --project .\Tests\WsLauncher.Tests.csproj -c Release --no-restore
# 对现有服务只读查询：
dotnet run --project .\Tests\WsLauncher.Tests.csproj -c Release --no-build -- --live-status
```

测试不通过真实数据库注册时只使用随机本机端口与虚拟回复。`--live-register`是明确的写操作，会在本机账号服创建一个随机测试账号并保留；仅在授权下执行。凭据只写仓库外server-runtime/ws-launcher-test-account.private.json，不输出到日志。不要把该文件入库。

发布产物为staging目录的JinlinLauncher.exe，验证后覆盖客户端根目录单机登录器.exe，保留其UI和账号/注册流程。当前构建为自包含Win64单文件，运行时需要的配置/资源嵌入程序集；没有旁路公开服务器密钥JSON。单文件打包不等同于保密机制，生产私有后端密钥仍应只保留在服务端。

## 文档目录统一为 JJMIR（2026-11-27后续修复）

这里的JJMIR仅指 `文档\My Games\JJMIR\MMOGame\Config`，不是产品/EXE/窗口或MMOGame包改名。当前对外入口仍为单机登录器.exe，配套Shipping及Core.u文件名不变。

GameProfileInitializer在启动游戏前用配套65536位置decoder读取安装目录DefaultEngine.ini，只修改Windows.StandardUser下唯一MyDocumentsSubDirName字段为配置JJMIR，保留其它文本、原编码/BOM与CRLF，重新按原算法编码、回读验证后原子替换。再向同一JJMIR目录生成20份配套配置，生成的MMOEngine字段与CRLF一致。游戏运行且需要修改时拒绝写入；已同步配置不重复覆盖。旧BY/SS目录不删除。

修复了旧PrepareProfileBytes的 `.+$` 正则吞掉CR问题；同时支持更新已有只读配置时临时解除只读、替换后恢复原属性，避免无效旧配置导致原子替换失败。没有替换加密Core.u、Shipping.exe或脚本包。

测试新增UTF8含/不含BOM、UTF16LE/BE的精确字段替换比较、路径安全、CRLF、运行时保护与只读恢复。明确授权的 `--repair-profile <ClientRoot>` 可以调用同一产品逻辑预先同步文档；它会修改DefaultEngine目录字段及文档配置，不启动游戏、不输入凭据，不应用于未授权客户端。

### 独立正常授权探针（仅测试账号）

`Tests/ProbeLauncher.cs` 的 `--probe-launch` 从HTTP读Ready状态、注册本次随机账号、走真实1280/1286并复用实际私有props中的正常LauncherAuthorization/GameLauncher；保持心跳直至游戏退出。不读取用户在现有登录器里的账号密码，不做注入或权限上下文绕过。若系统报告740需要管理员权限，由用户通过现有管理员登录器正常启动，不设置RunAsInvoker或其他兼容变量。

`--probe-cleanup <私有journal>` 只处理ownedBy匹配且账户格式为本探针wsp随机名的记录，并要求精确密码、无role、游戏PID已退出。最小权限注册数据库账号可能没有DELETE权限，此时记录MySQL错误号并保留记录；管理员可以显式提供 `--cleanup-admin-config <现有mysql-admin.cnf>`，通过官方MySQL客户端只清同一条记录，不变更数据库授权。不提供该参数就不隐式使用管理员凭据。该子命令不会启动客户端。已有角色、密码改变或不属于本探针的记录均不删除。

## 七职业创角界面配置持久化

新增 `SevenProfessionProfile` 与仅内嵌的ProfessionalConfig7.json。该资源来自同一客户端DefaultGame_7职业.ini中14个逐职业数组的精确值，不输出客户端JSON文件。它不是用整段模板替换用户设置：前6项必须与配套参考一致；6项时只追加第7行，7项时仅校正第7值（例如SelectDrawScale的6:100,100→6:125,100），其它键、段、注释、编码/BOM与CRLF保持。未知布局拒绝覆盖。

启动前对安装目录DefaultGame与文档MMOGame使用同一局部补丁；生成缺失文档时对原内嵌模板应用同一补丁，避免旧scale被重新带回。已正确修复的配置重复启动不改写；游戏运行且需要修改时拒绝覆盖。JJMIR、启动参数、账号密码/注册、动态列表与私有密钥保持原有约定。

本次59项测试通过，包括精确14行插入、前6项保护、用户偏好保留、已有第7scale校正、4种编码/BOM保持、运行时保护及重复启动0写入。实际已发布目录通过非UIhelper复验：20份配置全部有效，files written=0，未启动游戏。

候选只stage于 `D:\1.05\client-build-105\ws-launcher-seven-publish\JinlinLauncher.exe`。覆盖客户端主单机登录器前先正常关闭旧窗口，避免文件锁；不要强杀含用户输入的窗口。本子任务不代替发布编排。

## 隐藏设置入口与本机偏好

设置按钮已从控件树移除并设为不可见、禁用、不可Tab聚焦；原设置click入口移除，状态刷新不会把它重新启用。HTTP列表仍由编译地址 `http://127.0.0.1:8080/http/list.txt` 拉取，账号入口仍应用列表下发值，没有转成本地静态区服。

本机偏好存于 `%LOCALAPPDATA%\CQYH\WsLauncher\<安装目录身份>\preferences.dat`，使用Windows DPAPI CurrentUser与独立上下文实际加密，不是单纯改扩展名。只保存客户端目录、推广UUID、启动模式和超时；不存HTTP区服、认证入口、私钥或账号密码。首次读取旧Hidden launcher.json迁移后保留并隐藏原文件，不再向它Save。之后仅读写私有加密偏好。

记住账号密码仍使用安装目录已有remembered-login.dat及原CredentialStore，未迁移、删除、改写该文件格式。偏好迁移不读取这个凭据文件。

local_manifest.json继续作为更新元数据保留Hidden属性；更新commit/rollback遇到Hidden目标时只临时清Hidden完成替换并恢复，避免Windows覆盖Hidden文件的AccessDenied，不改变更新内容及回滚语义。旧launcher.json/local_manifest的隐藏操作不改其内容。

`UiStorageTests` 是普通Windows测试host，正常引用UI程序集，不启动真实requireAdministrator应用、不认证真实账号、不触发权限提示。覆盖DPAPI迁移/密文/回读/篡改拒绝、隐藏文件可保存、旧JSON不再重写、设置入口无法重新启用、原凭据路径和密封字节保留，以及隐藏更新元数据commit/rollback。它只操作自己创建的临时目录和测试凭据。

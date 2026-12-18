# WS 独立运行目录与生命周期

保留原生 1.05 多进程架构，增加无双入口所需的隔离配置和启动工具。工具不会修改 `D:\AccountServer`、客户端目录或源代码运行配置，也不会清理旧发布文件。

## 用户启动、关闭与查看状态

完成准备后，在 `D:\1.05\server-runtime-ws` 双击：

- `启动WS服务端.cmd`：先启动/复用本工具拥有的 WS 账号服，再通过现有 `server.ps1 Start` 启动游戏服务并等待就绪。
- `查看WS服务端状态.cmd`：只读查看账号、游戏服务和各入口端口。
- `关闭WS服务端.cmd`：调用原有 `control.py stop`，通过 Guard 排空角色、保存并正常关闭游戏与 MySQL，再向已验证身份的账号进程发送 Ctrl+C。

不通过任务管理器强制结束游戏，也不重复双击原生目录的启停文件。WS 与原生运行目录使用同一 MySQL 数据和核心端口；它们是两种配置入口，**不能同时启动两整套游戏进程**。当前 WS 运行实例仍保留原生客户端 8701 入口，并非删除原有功能。

账号服以独立隐藏控制台启动，日志位于 `logs/ws-account-stdout.log` 与 `logs/ws-account-stderr.log`；游戏窗口前后台继续由复制的 `launcher.json` 控制，默认 MySQL/证书后台，其余前台。账号进程记录会校验映像路径与创建时间，不根据 PID 单独认领或终止未知进程。

端口：账号主入口 8011、单机登录器回环别名 8001、私有票据后端 8012、无双游戏 `10.0.144.46:18701`、七职业显示只读握手 `10.0.144.46:18702`、原生入口 8701、现有 MySQL 33360。`http://127.0.0.1:8080/http/list.txt` 仍由用户 HTTP 服务维护；本工具不启动 HTTP、不生成或修改 list。

## 默认只读检查

```powershell
python Server/Tools/WsRuntime/prepare_runtime.py --check
```

不传动作也仅检查。输出逐项布尔检查、拥有的运行进程名和 `full_settings_sync_complete: false`，不输出连接串或后台密钥。布局未完成返回非零，并不代表已经运行的游戏异常。

```powershell
python Server/Tools/WsRuntime/ws_runtime.py status --runtime D:\1.05\server-runtime-ws
```

此命令需要运行目录的 `runtime-layout.json`，示例见 `runtime-layout.example.json`。该文件只有路径/端点/Realm ID，没有密码或后台密钥。

## 显式准备或重新生成运行目录

先正常关闭游戏及账号进程，然后执行：

```powershell
python Server/Tools/WsRuntime/prepare_runtime.py --prepare `
  --runtime D:\1.05\server-runtime-ws `
  --native-runtime D:\1.05\server-runtime `
  --account-config D:\AccountServer\appsettings.json `
  --account-exe D:\1.05\server-runtime\ws-account-server\WsAccountServer.exe `
  --ws-address 10.0.144.46 --ws-port 18701 --area 1 --group 1
```

前提：WS 分支的服务端已编译，WsAccountServer 已发布；`WsSettingsSync` 的明文快照、`prepare_entry_settings.py` 的批准清单存在；原有私有 MySQL 配置和导入标记有效。工具不编译、不导入 SQL，也不替换运行中的 EXE。

准备过程：

1. 检查无所属服务或账号进程仍运行；运行中拒绝准备。目标必须在授权 workspace 内，且不能通过 globalconfig/setting 等 junction 写回原生目录。
2. 可执行目录及不需要改变的 commonconfig 目录采用 junction，程序和 PDB 不复制。根 DLL/Lua 支持文件复制。
3. `globalconfig` 与完整 `commonconfig/setting` 复制为独立普通目录。先得到完整 native setting，再只覆盖 `approved_overlays` 清单中的六个已核验文件，校验 native 和 overlay SHA256，拒绝过期候选。
4. 从原运行目录复制生命周期控制、窗口配置和私有 MySQL 文件。vendor 采用 junction，沿用原有 MySQL 数据库，不建立第二份数据库。
5. 从指定账号服 JSON 中仅在运行目录生成 `bin/ws-compat.ini`，匹配 Area/Group 与 BackendKey；实际 secret 不进入仓库。原账号 JSON 不修改。
6. 从无双明文与 native 的 `item_armor.txt` 生成 `bin/equipment-template-ids.txt`：取正整数 ID 的并集，供编解码器判断装备模板类型。并集不表示客户端支持所有 native 装备，仍需功能校验。
7. 写入 `runtime-layout.json`、部署记录及三份 `.cmd`。不删除目标目录、不删除用户文件、不修改任何 EXE。

当前脚本有意要求账号配置的主入口 8011、回环 BackendListen 8012，与本次单机配置一致；变更部署端口时应先同步账号/Gate 配置，不悄悄改用其它端口。

## 在已运行实例安装控制文件

已有运行实例不应为了安装 `.cmd` 而执行完整 `--prepare`。可仅复制 `ws_runtime.py`、三份 `.cmd` 和无秘密的 `runtime-layout.example.json`（重命名 `runtime-layout.json`，核对路径和 Realm）到运行目录。这不修改运行配置或进程；随后只运行 `status` 验证。完整重建留在正常停服后执行。

## 尚未完成的 settings 范围

当前只部署入口所需的中文显示字段和经过键/数值检查的七职业基础属性。新增物品/属性/地图 ID、冲突键、字段语义和部分表结构仍有阻塞，不宣称全部无双 setting 已迁移。

`attributes2.txt` 无双只含五职业公式，因此保留 native 七职业完整数据；出生地图 142 的资源身份及六个初始装备模板已有单独核对。详情见 `WsSettingsSync/README.md` 和生成的完整审计。插件业务暂不迁移。

## 测试与验证范围

```powershell
python -m unittest discover -s Server/Tools/WsRuntime -v
```

测试覆盖 PID 复用拒绝、初始手动账号记录创建时间验证、运行中准备拒绝且不写目录、Realm/私钥格式预检、装备注册表并集、已有目录不被 junction 替换。本工具交付阶段仅运行只读 `--check` 和这些隔离测试，没有重复启动、关闭当前游戏或账号服；真正 start/stop 的长期行为还需在维护停服时验收。


## 七职业显示端口与旧运行版升级

WS启动脚本现在为账号进程显式传入`--class-availability`。这只开启每WS Realm游戏端口+1的`CQYHRC`固定只读能力回复，满足当前创角DLL显示第七职业；不是迁移插件玩法。当前为18702，账号程序默认不带flag时不开启。

start预检、等待端口、status就绪判断已包含该端口，且status验证18702监听PID属于本工具拥有的账号进程；外部占用不会被自动关闭。若旧账号进程仍运行但未有此端口，start会说明需正常stop/publish/start，不假装复用成功或自动强杀。

prepare的只读`--check`还检查运行目录ws_runtime.py是否含显式flag，以及WS端口+1是否合法；它不启动握手服务。游戏端口65535拒绝用于本profile。源码工具改动尚需统一复制到运行目录；不要仅更新EXE而遗漏脚本，亦不要在游戏运行中执行完整prepare。

最小握手由WsAccountServer承载，资源上限32连接、512帧前缀、2秒deadline，未知RPC关闭连接。账号/数据库/插件业务没有被授权给这一端口。升级后可按account README自测，在统一维护步骤正常停止后发布；本工具不擅自替换运行EXE。

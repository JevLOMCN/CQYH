# 环境、构建、部署与证据

## 已知位置（2026-11-29，重新核实后使用）

| 内容 | 位置 |
|---|---|
| 仓库 | `D:\1.05\1.05CQYH\CQYH` |
| 当时工作分支 | `codex/ws-sync-105`，不是切分支指令 |
| WS 运行实例 | `D:\1.05\server-runtime-ws` |
| 实际客户端 | `D:\WSCY\CQYH_无双\CQYH_无双` |
| C# 参考服 | `D:\TLCY\天龙传永\天龙游戏服务器\游戏服务器\游戏服务器` |
| 参考数据 | `D:\TLCY\天龙传永\游戏数据\Database\System` |
| 另一份历史技能参考 | `D:\soft\AAAyongheng\start-learling-english\CYServer\Game` |
| 审计与候选 | `D:\1.05\compat-audit-20261127`，日期是目录名，不代表文件都是旧版本 |

用 `git status --short`、`git branch --show-current`、`git rev-parse HEAD` 核实源码状态。运行目录中的部分文件是 junction；先解析目标，避免以为改了副本，实际修改了在线配置。不要为“保持干净”清理已有改动。

## 数据和工具

- Python：`C:\Users\Administrator\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe`。
- VS2022 Community；CMake 位于其 `Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin`；当前构建目录 `Server/build/vs2022`，Debug 工具集 `VCToolsVersion=14.43.34808`。版本可能变化，以本地缓存核实。
- 配置解码使用 `Server/Tools/WsSettingsSync/ws_settings_sync.py` 的 `decode_text`。实际 WS 加密配置使用既有 `source_text` 与本地密钥表；不要输出密钥或账号凭据。
- ENUM/字符串开头的表（new_ai、gamble、drop 等）用 `csv.DictReader`，不要套用只接受数字第一列的 `sync_basics.load`，否则会把整表错误读成空。
- Python 源码、JSON 和文档显式 UTF-8；配置先探测并保留原编码。不要依赖 Windows 默认 GBK。PowerShell 的 rg 路径参数不会展开 `*.cpp`，使用目录加 `-g '*.cpp'`。

## 不覆盖在线 EXE 的构建

构建 `gameworld` 静态库和相关测试；Gate 用现有 vcxproj 的 `/t:ClCompile` 只编译对象。在候选目录链接 EXE：从当前 UTF-16 `link.command.1.tlog` 取参数，去掉 `^` 头行，将 OUT/PDB/ILK/IMPLIB 都指向独立目录，保持原链接工作目录及工具集一致。参考审计目录中的 `stage_world_service_binaries.py`；使用前核实输入 tlog 对应当前构建，不复制旧候选冒充新编译结果。

测试目标也要重新构建；运行旧测试 EXE 不能证明刚改过的协议模块。按改动选择测试，协议重铸示例为 `test_ws_inventory_protocol`、`test_ws_protocol`、`test_ws_ui_protocol`，然后 CTest Debug 执行对应项目。

## 服务生命周期

```powershell
& $python D:\1.05\server-runtime-ws\ws_runtime.py status --runtime D:\1.05\server-runtime-ws
& $python D:\1.05\server-runtime-ws\ws_runtime.py stop --runtime D:\1.05\server-runtime-ws
& $python D:\1.05\server-runtime-ws\ws_runtime.py start --runtime D:\1.05\server-runtime-ws
```

`$python` 先设为已核实的解释器路径。部署前准备全部候选、差异清单和备份；用户已授权时直接正常保存部署，不重复要求确认。停止通过 Guard 保存并退出；不使用强杀替代。启动以 READY 和状态为准，端口打开不等于世界初始化完成。若替换失败，恢复该轮备份并验证就绪；若新功能验证失败，继续修复或明确回滚，保留失败证据。

## 真实 WS 探针

`probe_ws_functional_chain.Client`（运行目录）通过正常账号/角色/场景链创建自有一次性测试角色，`close()` 清理准确匹配的自有账号。角色名短随机后缀必要时用 6 位数字，避免非法名称导致误判登录故障。不要使用真实角色作为 GM、SQL 或战斗 fixture。

- `Client` 记录 `received`、`errors`、场景和 NPC。异步消息按本次请求起始游标截取，避免拿旧成功包当新结果。
- 场景加载：收到41后发送 WS642，等待39确认真实目的地。NPC 交互117、选项119；选项绑定当前交互 NPC，不能凭空调用传送成功。
- 测试准备使用 `probe_ws_basics.gm`。GM 参数被当作字符串时，`.cd false` 实际可能启用开关；不要用假布尔值。正式冷却断言走正常冷却。
- 物品17/35/128为真实库存记录，129交换、130删除；自建库存镜像必须处理交换，不能误报“假道具”。核对 GUID、容器/槽位、数量和保存重登。
- 错误必须按业务分类。例如无材料1803、敌对 NPC 交互3331、无城主资格8967；不要统统忽略，也不要把已知成功通知当失败。
- 使用最新 GS PID 对应日志。不能把旧进程错误计入当前候选。报告保存分支、文件 SHA、角色所有权、请求与结果、异常、GUI 是否验证。

客户端 Shipping 曾要求更高 Windows 权限，自动按键和正常关闭被拒绝。此时使用已授权的协议验证并明确视觉边界；不能改 PE/UAC 绕过权限。实际需要人工退出或登录时再说明具体步骤。

停服超时先区分仍在保存、退出清理异常、转储等待和真正不响应。2026-11-29 的GS曾在场景清理阶段生成大转储并延迟退出，后来自行结束；转储缺少system info，不能据此猜测根因。保留失败记录，不并发启动同实例或强杀；确认旧进程退出后，再通过生命周期工具完成停止和启动。只读调试附加需要准确存活PID及授权，进程已退出时附加失败不意味着权限被拒绝。


2026-11-30恢复时实查runtime/bin/commonconfig为普通目录，与仓库配置SHA不同；上表路径只是线索。每轮解析实际目录/链接和工作目录，以运行文件作为候选输入SHA，不能根据旧junction结论替换在线配置。


## 同仓库多任务与恢复

构建归档/链接与在线生命周期分别约定独占窗口。另一个任务可以准备独立候选，但不能在活动WS探针中重启唯一运行服。ClassSkillAudit runner的--pause-file会在当前probe完成正常角色清理后写pause.json并返回paused；先确认没有活动probe，再交接当前PID、最新技能配置SHA和续跑case，不把paused当通过或失败。用户在当前分支推进HEAD时重新核对并保留，不能按历史HEAD强制回退。

旧PCH可能记录另一Windows SDK根（Program Files与Program Files(x86)各有相同头），导致corecrt定义重复。先核对PCH/tlog和SDK根；仅失败少数源可用同一生产参数保留/FI并/Y-重编后真实Lib归档，结构头变化则重建本项目生成PCH及依赖对象。不要为此修改游戏源码绕过类型错误；/t:Lib空目标成功不代表静态库已重新归档，应核对实际库时间和链接输入。

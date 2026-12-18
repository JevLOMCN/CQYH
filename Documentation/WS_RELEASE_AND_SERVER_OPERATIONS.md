> 最新发布注意事项（2026-12-02）：请先读同目录《WS_RELEASE_FIXES_AND_NEXT_PUBLISH_20261202.md》。本次用户账号入口采用8008，后台票据为8012；旧Gate回归版本已撤回。精简快照shop619条仍是发布阻断，须处理后刷新清单。本轮默认按明确文件手动覆盖，脚本安装不是必需步骤。

# WS 服务端编译发布与目录管理手册

2026-12-02补充：后续新服基线和增量更新统一按 [精简目录与增量发布规范](WS_MINIMAL_INCREMENTAL_RELEASE_20261202.md) 执行；默认落点为 `D:/1.05/releases/CQYH-Server-Minimal-20261202`。保留目标服务器的私有配置和数据库，不用重新初始化来完成更新。

日期：2026-12-01。适用项目：CQYH C++ 服务端、WS Gate、WsAccountServer、当前 Windows 单机多进程部署。

本手册区分“已经运行验收的版本”与“新编译 Release 候选”。构建成功不等于服务就绪，服务就绪不等于全部玩法重新验收。末尾记录本轮实际 Release 结果。

## 1. 发布基线与目录分工

|位置|作用|是否上传游戏服务器|
|---|---|---|
|`D:/1.05/1.05CQYH/CQYH`|Git 源码仓库，当前分支 `codex/ws-sync-105`|不要求；建议构建机保存|
|`Server/build/...`|CMake、OBJ、LIB、PCH 等构建中间文件|不上传|
|`Server/NewServer/bin`|历史程序输出及基础配置；本机运行目录部分链接到这里|不能直接当完整发布包|
|`D:/1.05/server-runtime-ws`|当前已验收的 WS 实例，含运行配置与生命周期工具|需物化链接、处理私有配置后才能迁移|
|`D:/1.05/server-runtime`|当前共享 MySQL 引擎、真实数据、账号服发布目录|需分别迁移，不是整个目录无脑覆盖|
|`D:/1.05/releases/ws-release-20261201`|本轮独立 Release 发布与验收目录|成功验收后才作为候选来源|
|`D:/1.05/compat-audit-20261127`|历史部署清单、备份、证据|按需归档，不是服务器运行依赖|
|`Client/Patches/WS-20261201`|客户端 DLL、配置、UPK 快照|发到客户端补丁站/玩家客户端，不放进服务端 setting|

截至本手册起草时，已验收实例运行的是带 `_d` 后缀的原生程序。不要把“发布版本”与 CMake `Release` 配置混为一谈；切换 Release 必须同步程序名、依赖 DLL、Guard 配置及启动工具。

## 2. 构建机准备

- Windows x64；VS2022 Community，安装 MSVC x64 C++、Windows SDK、CMake。当前实际工具链使用 MSVC14.43、SDK10.0.22621.0。
- CMake 最低3.25，C++23。仓库有 `Server/CMakePresets.json`。
- Python3.11+；当前工具曾使用 `C:/Users/Administrator/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe`。服务器须安装自己可维护的 Python，并修改启动包装脚本，不依赖 Codex 用户缓存存在。
- .NET8 SDK 用于编译账号服；自包含账号服发布后，目标机不需要 SDK。
- 保留仓库第三方库及其许可。不要从网络随意替换 MySQL/Lua/GPK DLL，也不要混用x86/x64。
- 构建前确认 Cursor 等协作者没有同时修改同一发布输入或运行共享构建。记录 Git HEAD、dirty files 及源码哈希；脏工作区构建不能只靠 HEAD 唯一还原。

## 3. 独立编译 Release

### 3.1 C++ 核心程序

默认 `CQYH_OUTPUT_TO_BIN=ON` 会写到 `Server/NewServer/bin/<service>`。本机这些位置有运行目录 junction，发布构建应显式关闭，避免覆盖运行中的程序。

在 VS2022 x64 Native Tools 命令环境执行：

```powershell
$Repo = 'D:\1.05\1.05CQYH\CQYH'
$Build = "$Repo\Server\build\release-publish-20261201"
$CMake = 'C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
& $CMake -S "$Repo\Server" -B $Build -G 'Visual Studio 17 2022' -A x64 `
  -DCQYH_OUTPUT_TO_BIN=OFF -DCQYH_BUILD_TOOLS=OFF `
  -DCQYH_BUILD_TESTS=ON -DCQYH_BUILD_NAMESERVER=ON `
  -DCQYH_MSVC_COMPILE_PROCESSES=2
if ($LASTEXITCODE -ne 0) { throw 'CMake configure failed' }
& $CMake --build $Build --config Release --target `
  gameserver gateserver manageserver dbserver balanceserver loginserver nameserver --parallel 2
if ($LASTEXITCODE -ne 0) { throw 'Release build failed' }
```

关闭 `OUTPUT_TO_BIN` 后，程序通常在 `$Build/NewServer/src/<service>/Release/`，以实际生成路径为准。Release 名字如 `gameserver64.exe`；Debug 为 `gameserver64_d.exe`。

NameServer 默认不参与顶层构建，需显式启用。证书服与 Guard 当前依赖既有预编译组件，不在上述七个源码目标内；发布清单应分别注明它们的来源/哈希，不能声称整套辅助组件都由本次 Release 重编。

独立构建树不要复用旧 Debug PCH。若遇 `corecrt.h` 重定义，检查 SDK 的 Program Files 与 Program Files(x86)路径混用，统一 VS 环境后重建相关 PCH；不要改业务源码规避系统头冲突。

### 3.2 账号服

```powershell
dotnet publish "$Repo\Server\Tools\WsAccountServer\WsAccountServer.csproj" `
  -c Release -r win-x64 --self-contained true `
  -o 'D:\1.05\releases\ws-release-20261201\account'
if ($LASTEXITCODE -ne 0) { throw 'Account publish failed' }
& 'D:\1.05\releases\ws-release-20261201\account\WsAccountServer.exe' --self-test
```

发布整个账号服输出目录，不只拷贝 EXE。真实 `appsettings.json` 在服务器私有配置目录生成，不打进公共包或 Git。

### 3.3 检查和版本清单

- 按改动构建并运行相关协议测试；运行 `ctest --test-dir <构建目录> -C Release -N` 查看测试名，先确保对应测试目标已编译，再执行相关测试，不能把“没有测试可运行”当通过。
- 使用工具专属候选生成/校验器验证实际配置。`ClassSkillAudit/validate_candidate.py`要求带manifest的技能候选，不是任意目录的通用校验命令。
- 每份发布记录 Git HEAD、脏文件清单/哈希、工具链、构建配置、程序与数据SHA256、数据库备份编号、上一版本、启动结果和未验边界。
- GS/Gate/Manage涉及交易协议修改时整体配套；内部协议头或公共结构改变时检查全部服务的编译依赖，不只换GS。

### 3.4 组装本机候选目录

仓库提供 `Server/Tools/Release/prepare_release.py`，只写新的候选目录，不启动服务。它物化junction、复制配套DLL和辅助程序、替换真正的Release核心文件、改候选控制器文件名，并把开发机客户端来源校验改为包内参考文件。

```powershell
& $Py "$Repo\Server\Tools\Release\prepare_release.py" `
  --runtime D:/1.05/server-runtime-ws --build $Build `
  --account-publish D:/1.05/releases/ws-release-20261201/account `
  --output D:/1.05/releases/ws-release-20261201/runtime `
  --allow-private-config-copy
```

`$Py`须先设为本机Python绝对路径。输出包含私有配置，禁止进入Git或公开下载目录。输出目录必须不存在；不会清空旧候选。组装器初始保留原datadir，须在正常停原服后冷复制完整数据到候选独立数据目录并修改候选`my.ini`，再做启动验收。输出不是自动完成了远程IP/路径迁移的安装包。

## 4. 服务器上的推荐实体目录

下面是部署目标结构。它是目录管理约定，不表示当前脚本已支持任意路径自动迁移。

```text
D:\CQYH\
  releases\<版本号>\             # 只读版本包：程序、配套配置、manifest
  runtime\                      # 当前运行实例，使用普通目录与实体文件
    启动WS服务端.cmd
    关闭WS服务端.cmd
    查看WS服务端状态.cmd
    ws_runtime.py
    control.py
    console_signal.py
    console_mode.py
    server.ps1
    launcher.json
    runtime-layout.json
    my.ini
    mysql-admin.cnf              # 私有
    credentials.json            # 私有；按实际工具需求配置
    database-imported.flag      # 数据库完成准备后才生成
    item_binding_index.py
    teleport_link_index.py
    ws_quest_teleport_index.py
    account\                   # WsAccountServer完整publish输出
    vendor\mysql-26.10.0-winx64\ # MySQL完整运行发行目录
    bin\                       # 游戏程序共同工作目录
      global_config.lua
      globalconfig\            # 本服私有覆盖及服务配置
      commonconfig\
        setting\               # 全量游戏表和modifier_tree.mdf、派生任务索引
        script\                # Lua、NPC、新AI等
        scene\                 # 场景/地形/刷怪数据
        cheat\                 # 原运行配置确实引用时保留
      gameserver\gameserver64.exe
      gateserver\gateserver64.exe
      manageserver\manageserver64.exe
      dbserver\dbserver64.exe
      balanceserver\balanceserver64.exe
      loginserver\loginserver64.exe
      nameserver\nameserver64.exe
      certserver\              # certserver64_d.exe + 同目录全部 DLL（含 MySQL/openssl 与 MSVC 调试 CRT：MSVCP140D 等；干净云服无 System32 调试库时必须随包带上）
      _GUARD\                  # Guard、guard_config.lua及依赖
      dyncodebin64\            # 当前版本实际依赖的动态组件
      equipment-template-ids.txt
      item-bind-types.txt
      ws-teleport-link-map.txt
      ws-compat.ini             # 私有后端密钥
      *.dll                     # 根目录原有配套动态库
      log\
    logs\
  private\account\appsettings.json
  data\mysql\                  # 持久数据库，独立于版本程序
  backups\<备份编号>\           # 数据、配置、程序和manifest
  http\                        # 区服list和客户端补丁站（独立HTTP服务）
```

当前已验收 Debug 程序沿用 `_d` 文件名。新Release目录树中的无后缀程序必须先完成第7节的启动/Guard适配，不能直接拿现有Debug控制器启动。

## 5. 到底上传哪些文件和数据

### 首次部署必须准备

1. **配套游戏程序与动态依赖**：七个核心程序及证书/Guard/动态组件，保留每个子目录的依赖DLL；同时保留原 `bin` 根目录DLL。至少核对Lua、GPK、MySQL及其SSL/crypto、ICU、VC运行库等。依赖以链接输出和实际运行载入为准，不能仅凭文件名猜测哪些可删。
2. **完整游戏数据**：以最新运行实例为基线物化 `commonconfig/setting`、`script`、`scene`及被配置引用的其余目录。不能只上传这次修改过的几张表，否则新服务器没有基础地图、AI和NPC。
3. **配置和索引**：`global_config.lua`、完整`globalconfig`、NameServer/Guard配置、equipment/item绑定/任务传送等派生索引、`ws-compat.ini`。私有内容由受控渠道传输。
4. **账号与生命周期工具**：账号publish完整目录、当前正在使用的`control.py`等运行工具、三份cmd和运行布局文件。不要用仓库中的旧模板覆盖后续已经部署的Commerce持久开关逻辑。
5. **数据库**：迁移当前真实业务库和用户数据，包含账号、角色、物品、任务、天赋、邮件、GMM订单及余额相关记录。当前本机datadir存在`cqyh_name`、`cqyh_names`；业务表/分库以实际服务连接和SQL实例为准，不能仅凭目录名排除其他业务库。
6. **MySQL与主机运行环境**：对应版本完整引擎、服务器私有`my.ini`/管理凭据，所需VC运行环境及Python。保留辅助旧程序真正依赖的运行库，不能假定只安装最新VC就覆盖全部旧依赖。
7. **外部HTTP入口**：区服列表、客户端更新清单/补丁文件和对应HTTP服务配置。游戏启动脚本不代替启动HTTP站点。

### 更新已有服务器

上传本次manifest列出的程序、数据和索引差异；正常停服后应用。保留现场IP/数据库密码/BackendKey、玩家数据库和本服设置。只有明确的迁移才更新SQL，不能每次发版重新导入初始化库。

### 不需要上传或不能公开的内容

- 不上传源码构建树、OBJ/PCH/LIB/PDB/ILK等中间产物；PDB可单独归档供排障，不放公共下载目录。
- 不上传日志、崩溃转储、临时测试账号、测试探针夹具、旧部署备份到玩家补丁包。
- 私钥、数据库密码、BackendKey只部署到服务端私有位置，不进Git、不进客户端、不进公开HTTP目录。
- 客户端`MMOGame/Config`是专用加密格式；不能把服务端明文setting直接复制过去。

### junction与数据库迁移

当前 `server-runtime-ws/bin/<服务>`、`commonconfig/script`、`scene`及`vendor`等存在junction。迁移时必须沿链接复制真实内容，目标包内不得残留指向开发机D盘的重解析点。普通压缩/同步软件对junction处理不同，打包后逐项检查文件存在及SHA，再检查 `Get-ChildItem <包目录> -Recurse -Attributes ReparsePoint` 无未批准链接。不要用排除全部junction的命令制造缺文件包。

数据库采用以下任一方式：

- 维护窗口正常保存停服；MySQL正常退出后，对完整datadir做同版本冷备并恢复。不要只拷两个库文件夹或遗漏InnoDB系统文件。
- 使用该MySQL版本配套的`mysqldump`做完整逻辑备份，包含业务库、存储过程/触发器/事件等所需对象；到目标库恢复并重新配置最小权限账户。升级MySQL时先验证字符集/认证插件/表布局，不用旧系统库覆盖新版本系统库。

`database-imported.flag`只是工具标志，不会替你导入数据库。源码附带SQL用于新服初始化参考，不能代替现服玩家备份。

## 6. 首次部署与基础设置

### 6.1 修改入口、IP与区服

|设置|文件|操作要点|
|---|---|---|
|WS账号入口及区服|私有`appsettings.json`|Listen、Servers.Id/Enabled、AreaId/GroupId、Endpoint/WsEndpoint、ConnectionString；使用example建立，不复制示例密码|
|账号后端|同上及`bin/ws-compat.ini`|BackendListen与BackendKey必须与Gate一致，私有API保持回环|
|生命周期端点|`runtime-layout.json`|account_exe/account_config换成目标机路径；realm_id、ws_endpoint、各端口匹配现场|
|原生服务地址及数据库覆盖|`bin/globalconfig/area_config.local.lua`|由`area_config.lua`Include，再覆盖ServerConfig；同步区/组与内外地址，不全局替换所有127.0.0.1|
|Gate监听与连接容量|`globalconfig/gtconfig.lua`及本服覆盖|原生GT和WS入口不同；确认最终覆盖值，改IP不能只改列表|
|HTTP列表|独立HTTP站点的`http/list.txt`|客户端可访问的账号/游戏地址；本机127.0.0.1地址只适合同机，不可直接给外网玩家|
|七职业显示|账号启动参数`--class-availability`|当前脚本显式传入，按WS端口+1监听；需本机实际IP，公网NAT地址不能直接作为本机绑定地址|

当前本机参考端口：8011账号、8001回环别名、8012私有票据、18701 WS游戏、18702七职业能力、8701原生入口、33360 MySQL；证书8111/NameServer8909/Guard8810为内部服务。

**Guard（GD）8810 故障特征**：Manage 日志反复 `try to connect to GD` → `ShareMem net connect failed: 0100007F:8810`（127.0.0.1）→ `try connecting to 127.0.0.1:8810 via simple net`，并伴随 `GD disconnected`。说明 Manage 已起但未维持与 **guardserver64** 在 `dwGuardPort`（默认 8810）的会话：Guard 未监听、已崩溃、凭据不匹配，或启服时 Guard 尚未完成认证。`ShareMem net connect failed` 在 Guard 尚未建立共享内存监听时属常见首连竞态，应很快回落到 TCP；若长期循环则 Guard 不可用。自检：`netstat -ano | findstr :8810`；`python control.py guard-status`；查看 `bin\_GUARD\log` 是否出现 `opened listen port at 127.0.0.1:8810`。`control.py start` 顺序为 MySQL → Cert → NameServer → **Guard（等待 8810 监听并认证）** → Manage 等核心服务；勿单独先开 Manage。`bin\log` 只读会导致 Guard 清理日志失败，启服前需可写（`ensure_runtime_bin_log`）。仅对玩家开放确需的入口，数据库/票据/内部端口不要按“全部端口”公开。使用NAT时，区分本机监听IP与对外公告IP；当前工具对literal本机IP/固定端口有约束，端口改动需检查`control.py`、`ws_runtime.py`及Guard，不能只改JSON。

账号例子见`Server/Tools/WsAccountServer/appsettings.example.json`；运行布局例子见`Server/Tools/WsRuntime/runtime-layout.example.json`。

当前验收环境是本机/同网段部署。账号七职业握手把WsEndpoint地址用于本机监听，尚未提供NAT下“内网绑定IP/公网公告IP”分离的一键配置；公网IP不在本机网卡上时，需要先适配并在目标服务器验证这条链，不能声称只改list就已完成外网部署。仓库也不包含完整生产私有配置和所有预编译辅助组件，新机器需取得已验收运行包，不能只clone源码就省略这些依赖。

### 6.2 数据库与运行窗口

- `my.ini`：修改`basedir`、`datadir`；当前工具固定使用33360，若改端口须同步控制器、账号连接、原生DB配置及管理连接。
- `mysql-admin.cnf`：目标机私有管理凭据；不要把密码拼在命令行或写到公开文档。
- `launcher.json`：`display_mode`及`service_display_modes`决定前后台；`commerce_enabled: true`必须保留，当前控制器只为Gate注入商业环境开关。
- 改窗口模式后正常stop/start，不在运行中尝试重新认领另一套进程。

```json
{
  "display_mode": "background",
  "service_display_modes": {"mysql": "background", "certserver": "background"},
  "commerce_enabled": true
}
```

### 6.3 常改玩法设置

|需求|主要入口|配套要求|
|---|---|---|
|出生地图、坐标、初始装备|`globalconfig/newroleconfig.lua`及职业初始化链|确认实际生效覆盖、地图/物品合法；不会自动迁移老角色|
|等级上限|`globalconfig/gameworldconfig.lua`的`nLevelLimit`及职业/经验表|必须配齐经验、技能成长、客户端等级显示，不能只改单一上限|
|经验、职业属性|setting中的经验/attributes1/attributes2等实际表|按列名及主键修改，确认最终消费字段，不凭表名猜倍率|
|技能/铭文|`spell.txt`、`spell_var.txt`、`rune.txt`、成长表、`modifier_tree.mdf`|MDF为二进制；需节点/引用校验和程序处理器配套，不能文本编辑|
|物品/装备|`item.txt`、`item_armor.txt`及属性/随机池表|装备资格、主属性、Gate索引与客户端模板同步|
|商城|`real_money_shop.txt`|ID/价格/数量/币种和客户端展示对应，禁止用缺失价格当0|
|NPC、怪物AI|`npc.txt`、`new_ai.txt`及`script/newai`|ScriptName对应真实脚本；Server元数据行不是默认数据行|
|地图刷怪/NPC坐标|`scene`中的SCN及引用配置|保留原场景块/偏移，使用现有工具，不能直接按文本拼二进制|
|爆率|`drop_npc_id.txt`、`drop_group.txt`|使用已有爆率同步流程，按模板ID核对；不以Boss出现代替掉落验收|
|NPC对话和传送|Lua/BT、场景NPC、传送表、任务索引|同时核对条件、金币、目标坐标与完成反馈|

保留文本原BOM/编码/CRLF和Tab列；不能用Excel另存丢列。`CTabFile`可能把空单元格继承物理默认行，装备应为0的值必须明确写0。修改任务后同步`ws_quest_teleports.txt`来源SHA；修改装备后同步`equipment-template-ids.txt`；`item-bind-types.txt`由当前启动准备逻辑按表重建。索引来源不匹配时先重生候选，不强行关校验。

## 7. 启动、关闭和Release接入

### 7.1 已验收实例

```powershell
$Py = 'C:\Users\Administrator\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe'
$Run = 'D:\1.05\server-runtime-ws'
& $Py "$Run\ws_runtime.py" status --runtime $Run
& $Py "$Run\ws_runtime.py" start --runtime $Run
# 维护停服：正常排空角色、保存、退出核心服和MySQL
& $Py "$Run\ws_runtime.py" stop --runtime $Run
```

也可双击运行目录三份cmd。完整WS启动入口负责账号服及七职业显示，不要只调用`server.ps1 Start`而漏启动账号；HTTP列表站仍需独立运行。

迁移机器时，把cmd与`server.ps1`中的Codex专用Python路径改成目标机安装路径，或在确认正确Python后使用上述显式命令。不要同时启动原生和WS两整套服务；它们当前共享数据库和核心端口。

启动顺序由工具控制：账号入口→MySQL→证书/NameServer/Guard→Manage/DB/Balance/Login/Gate/GS，等世界加载就绪。观察status的`ready`、各进程/端口身份与最新日志，不以“窗口都出来了”代替READY。

### 7.2 Release必须适配的地方

1. 在候选运行目录复制当前控制器及工具，不能直接编辑线上控制器来试验。
2. 将核心七服务及NameServer使用的`*64_d.exe`改为实际Release名字；预编译证书/Guard仍按原真实名字启动，不把Debug程序改名冒充Release。
3. 检查`_GUARD/guard_config.lua`及辅助脚本，必须监控候选路径/Release文件名和正确工作目录；检查所有绝对路径。
4. 各核心进程共同cwd为候选`bin`，Guard按其`_GUARD`目录启动。只双击GS子目录EXE会找不到相对配置。
5. 候选运行布局/账号配置/数据库路径独立确认。不要复制旧`processes.json`、`ws-account-process.json`、锁文件认领线上PID。
6. 与现服共用端口/数据库时，先正常停现服，再启动候选；失败正常停止候选并恢复原实例。不得并行写同一MySQL datadir。

## 8. 发布、回退与验收操作表

1. 确认分支/构建输入冻结，生成manifest和SHA256；保留当前线上版本及配置哈希。
2. 发布包传到服务器新目录，校验SHA；私有配置在目标机生成/受控迁移，物化全部junction。
3. 维护停服，确认角色保存和MySQL退出完成。若stop报错，不继续覆盖或强杀；先确认残留进程和保存状态。
4. 做数据库及配置备份，再按manifest替换程序/配置/索引。保留原版本恢复入口。
5. 启动并等待READY；检查日志，使用自建账号验证登录、进入角色、正常退出保存。只针对本次改动做功能检查，不重跑已验收全职业矩阵。
6. 发布记录分别填写构建、离线检查、启动READY、真实WS、GUI；没做的保持未验。账号self-test不是实际登录链验收。
7. 若回退，先正常停候选，按配套manifest恢复程序/配置；新GMM订单/邮件附件、天赋存档尾部、新装备槽已落库后不能盲退早期不兼容程序。必要时使用一致的数据恢复计划，不仅换旧EXE。

日常备份将数据库、私有配置、版本manifest及程序版本关联保存。日志和转储独立归档并限额，不清理仍用于当前故障诊断的证据。角色/物品/邮件/GMM数据不按日志清理。

## 9. 常见故障定位

|现象|首先检查|
|---|---|
|CMake找不到编译器|VS C++安装、x64工具环境、执行权限、configure.log|
|缺DLL/入口点错误|同架构/同版本依赖、Release与Debug库选择、程序工作目录|
|Release启动找不到EXE|control与Guard仍硬编码`_d`，或打包漏了junction目标|
|READY一直false|最新PID日志、内部端口、数据库、配置引用；不反复叠加启动|
|账号可连、角色进不去|账号Realm/Area/Group、WS端点、BackendKey、票据后端、客户端列表|
|第七职业不显示|账号`--class-availability`和WS端口+1握手，实际绑定IP|
|任务索引过期拒绝启动|任务表与派生metadata SHA，按最新输入重生|
|交易入口无响应|GS/Gate/Manage配套版本、`commerce_enabled`及Gate注入环境|
|停止超时|Guard正常保存/角色排空、最新日志；保持数据库运行直至安全结束|

## 10. 本轮实际Release验收记录

发布目录：`D:/1.05/releases/ws-release-20261201`。

|阶段|实际结果|证据|
|---|---|---|
|独立Release构建|七服务全部生成，增量重编后退出0|`audit/build-release.log`|
|首次构建问题|法师五处普通std::min/max调用被Windows宏展开；改为括号调用，不改数值和条件|`audit/build-release-first-failed.log`及本次源码diff|
|账号服Release|win-x64自包含发布及self-test通过；首次NuGet受限失败已保留，宿主重试成功|`audit/account-publish-retry.log`、`account-self-test.log`|
|Release协议检查|ws_protocol、ws_ui_protocol、ws_inventory_protocol三项全部通过|`audit/ctest-release.log`|
|包目录检查|无残留重解析点；启动脚本及Python语法检查通过|本轮打包检查|
|实际启动|账号、MySQL、七核心和辅助程序均正常启动，WS18701/原生8701状态READY|`audit/release-start.log`、`release-status.json`|
|真实WS登录与保存|自建战士1569进入地图142；收到Manage分线回包；正常保存小退再进入；正常清理|`audit/release-smoke.json`，success=true|
|正常退出和恢复|候选经Guard正常保存退出，数据库正常停止；原`server-runtime-ws`恢复READY|`audit/lifecycle-result.json`，三项release_ready/smoke_passed/original_restored均true|

构建基线为Git提交`14b5d3b4`加工作区修改，包含本次宏兼容修正及Cursor当时的道士源码。Cursor在初次构建后修改了道士模块，已在用户要求停止重编之前完成一次GS增量跟进，`audit/build-cursor-followup.log`退出0；最终源码哈希归档为`audit/source-inputs-final.json`，两份变化源码保存在`audit/source-snapshot/`。本轮包内MDF为18681节点，配置刷新检查无额外差异。此记录不把Cursor尚未完成的道士功能算作验收通过。

发布目录中的`runtime/`是实体运行文件；根`account/`是账号服初始publish暂存，运行时使用`runtime/account/`；`audit/`是证据；维护窗口生成的`data/mysql/`是验收副本，包含私有玩家数据，不能公开，也不能用它覆盖之后继续运营的正式数据库。服务器实际迁移应恢复选定时间点的一致备份。

本次最后实际执行的验收命令（不编译、不重新组装程序）：

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File `
  Server/Tools/Release/Invoke-ReleaseAcceptance.ps1 `
  -SourceRuntime D:/1.05/server-runtime-ws `
  -ReleaseRuntime D:/1.05/releases/ws-release-20261201/runtime `
  -Python C:/Users/Administrator/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe `
  -ReportDirectory D:/1.05/releases/ws-release-20261201/audit `
  -WindowConfirmed -ReuseDatabaseCopy
```

首次应省略`-ReuseDatabaseCopy`，由脚本在原服正常停止后冷复制数据；该参数仅用于显式复用已停止、自有的验收副本。运行前必须独占启停和联机窗口。本机脚本依赖SourceRuntime中的既有诊断模块；它不是新服务器无需准备的一键验收工具，新服务器仍需按第8节用正常客户端验证。

保留的中断/失败记录：

- Cursor占用生命周期锁时，本次切换曾被拒绝；没有强制解锁或结束Cursor进程。用户确认暂停其启停/联机后才继续。
- 首次候选已READY，但登录探针错误要求MySQL监听PID等于启动PID。实际Windows MySQL有启动父进程和监听子进程，探针在登录前退出，没有据此判为服务故障。改为验证同一候选映像和真实父子关系后，使用同一Release程序与验收副本完成登录；首轮证据保留在`audit/first-start-ready/`。
- Windows PowerShell5重定向可能产生UTF-16LE JSON；读取证据需识别BOM。编排脚本按真实native退出码处理stderr，确保失败时仍走正常停服和恢复分支。

本轮最终状态：**Release候选已正常停止；当前运行的是恢复后的原实例，不是把线上永久切到Release。**后续正式切换仍按维护发布流程执行。三项协议测试和真实登录保存通过，不代表全职业重新验收；GUI、全新Windows Server环境、外网NAT及长期负载未在本轮覆盖。程序SHA及证据摘要见同目录`WS_RELEASE_ACCEPTANCE_20261201.json`；完整静态包哈希为发布根目录`package-manifest.private.json`，不含数据库运行文件的逐文件校验。

## 11. 增量发布与云服整包对外发版

本节区分三类产物，避免混用：

| 产物 | 典型路径 | 用途 |
|---|---|---|
| Release 候选包 | `D:/1.05/releases/ws-release-YYYYMMDD-vN/` | 本机构建、验收、增量补丁的基线 |
| 云服整包 | `D:/1.05/releases/ws-release-YYYYMMDD-vN-云服整包/` | **仅大版本 / 新机房**：压缩后上传开箱（含 `data\mysql`、全 `runtime`） |
| 热补丁-最新 | `D:/1.05/releases/ws-release-YYYYMMDD-vN/热补丁-最新/` | **日常默认**：小文件夹上传 + 云服 `Apply-Hotfix.ps1` |
| 线上运行目录 | `C:/CQYH2/ws-release-.../`（云服） | 解压后的正式区服，不是开发机 `server-runtime-ws` |

命名约定：`ws-release-` + `YYYYMMDD` + `-vN`（当日第 N 版）；云服整包在同等版本号后追加 **`-云服整包`**。示例：`ws-release-20261201-v2-云服整包`（见 `releases/ws-release-20261201-v2-云服整包/`）。

### 11.1 增量发布（在已有 Release 候选上改，不另起全量包）

适用：只换部分 EXE、表或脚本，上一版 Release 已验收，现网或候选 `runtime/` 已验证改动。

**改哪些目录（原则）**

1. **C++**：在独立构建树 `Server/build/release-publish-...` 用 `CQYH_OUTPUT_TO_BIN=OFF` 只编受影响目标（如仅 `gameserver` / `gameworld`）。不要把中间产物写回 `server-runtime-ws`。
2. **写入候选**：把 Release 二进制与配置同步到 `releases/ws-release-.../runtime/bin/...`（按改动范围：单服务子目录、`commonconfig/setting`、`script`、`scene` 等）。参考 incremental 示例：`compat-audit-20261127/sorcerer-missile-fix-20261201/patch_release_v2_incremental.py`。
3. **派生索引**：改 `quest.txt` / 装备表后同步 `ws_quest_teleports.txt`、`equipment-template-ids.txt` 等；启动准备逻辑会重建的索引以工具为准，见第 6.3 节。
4. **元数据**：更新 `package-manifest.private.json` 中变更文件 SHA、`RELEASE_NOTES.zh-CN.md` 增量小节；在 `audit/` 或 `Documentation/` 留 `INCREMENTAL_*.json` 证据。

**如何验证（本机）**

| 步骤 | 命令 / 动作 |
|---|---|
| 协议回归（若动到共享协议） | `ctest --test-dir <构建目录> -C Release` 相关 `ws_*_protocol` |
| 账号服 | 仅当重 publish：`<account>\WsAccountServer.exe --self-test` |
| 候选启停 | `ws_runtime.py start/stop/status --runtime <候选 runtime 绝对路径>` |
| 玩法冒烟 | 针对本次改动登录验证；全职业矩阵不强制重跑 |
| 重解析点 | `Get-ChildItem <runtime> -Recurse -Attributes ReparsePoint` 应为空 |

增量**不要求**重跑 `prepare_release.py` 整包组装，除非 junction 未物化或要从新 runtime 基线重生。

**同步到云服 `CQYH2\...\release`（已有区服 · 日常默认 = 热补丁）**

云服根一般为 `C:\CQYH2\ws-release-20261201-v2`（与解压文件夹名一致）。不要上传 release 根下残缺 `account\`。

1. 开发机刷新热补丁目录：

```powershell
& 'D:\1.05\开区管理控制台\发布\Build-Hotfix.ps1' `
  -BaselineRelease 'D:\1.05\releases\ws-release-20261201-v2'
# 输出：...\ws-release-20261201-v2\热补丁-最新\
```

2. 只上传 `热补丁-最新` 文件夹（体积目标 &lt;50MB），云服一行应用：

```powershell
powershell -ExecutionPolicy Bypass -File C:\CQYH2\热补丁-最新\Apply-Hotfix.ps1 `
  -TargetRoot C:\CQYH2\ws-release-20261201-v2 `
  -SelfTest
```

`Apply-Hotfix.ps1` 行为：预建 `bin\log` / `reports`、去只读；清理 `runtime\account` 仅保留 `appsettings.json` + **3 文件**；覆盖控制脚本、`guard_area.local.lua` / `area_config.local.lua` 上报路径、`certserver`/`_GUARD`/`gmserver` 调试 CRT DLL、并列更新 `开区管理控制台\`；可选 `-SelfTest` 跑账号服 self-test 并检查 guard/cert CRT。

3. 玩法增量（GS/表/场景）超出热补丁清单时，仍按 `SERVER_COPY_LIST.txt` 或 manifest 覆盖 `TargetRoot\runtime\bin\...`。**不要**为此重打整包 zip。

**整包 zip** 仅用于：云服尚无该版本目录、需 `data\mysql` 副本、或 junction/全树不可用。见 11.4。

### 11.2 云服整包（对外压缩包）目录规范

整包 = **已验收的 Release 候选** + **区服 data** + **开区管理控制台（含 BundledAccountServer）** + 开箱说明；**不得**包含 release 根级 `account\`（历史上易误拷成残缺包）。

**从哪个 baseline 拷贝**

- 源：`D:/1.05/releases/ws-release-YYYYMMDD-vN/`（须含 `runtime/`、`data/`、`package-manifest.private.json`、`audit/`、已更新的 `RELEASE_NOTES.zh-CN.md`）。
- 账号：运行时使用 **`runtime\account\` 仅 3 文件**（见下节），不是 `dotnet publish` 全目录，也不是 release 根 `account\`。

**`runtime\account` 三文件规则**

1. `WsAccountServer.exe`（单文件自包含，约 ≥30MB；验收 SHA 见覆盖包 README）
2. `.class-availability-any-fallback`
3. `CLASS_AVAILABILITY_ANY_FALLBACK.txt`

保留现场已改的 `appsettings.json`；**禁止**混入 `hostfxr.dll`、`hostpolicy.dll`、`coreclr.dll`、`*.deps.json`、`WsAccountServer.runtimeconfig.json` 等框架地毯（会导致云服 “No frameworks were found”）。

**开区管理控制台 Bundled**

整包内并列目录 `开区管理控制台\`，须含：

- `开区管理控制台.exe`
- `BundledAccountServer\`（同上 3 文件，供控制台「一键部署账号服」）
- `Templates\`（`control.py`、`server.ps1` 等）

云服解压后运行 `开区管理控制台\开区管理控制台.exe`；`runtime\` 与控制台目录同级。上传时必须 **整目录**，不要只传 EXE。

**整包推荐顶层结构**

```text
ws-release-YYYYMMDD-vN-云服整包\
  先看这里.txt
  一键应用.bat          # 可选：仅校验 runtime\account 三文件
  DO-NOT-USE-release-account.txt
  不要用-account目录-请用runtime-account.txt   # 与 v2 示例一致
  RELEASE_NOTES.zh-CN.md
  package-manifest.private.json
  SERVER_COPY_LIST.txt    # 建议从 baseline 带入，便于增量运维
  audit\
  data\mysql\             # 验收用库副本，体积大；公开分发前确认数据合规
  runtime\                # 完整可启停候选
  开区管理控制台\         # 含 BundledAccountServer
```

**禁止**

- release 根 `account\`（若存在只有说明文件的陷阱目录）
- 带 junction 未物化的 `runtime`（打包前扫描重解析点）
- 把开发机 `D:\1.05\server-runtime-ws` 未停服热拷贝进整包

### 11.3 整包自检清单（出包与云服落地）

在开发机 `...\ws-release-...-云服整包\runtime` 或云服 `C:\CQYH2\...\runtime` 执行：

```powershell
cd <runtime>\account
.\WsAccountServer.exe --self-test    # 应 All passed，退出码 0
Get-ChildItem . -Force | Where-Object { $_.Name -ne 'appsettings.json' } | Select-Object Name
# 仅应看到上述 3 个文件名
```

```powershell
cd <runtime>
python ws_runtime.py status          # 或控制台查看状态
python control.py start-db           # 库已在跑时应 adopt，不应再起第二个 mysqld（如 33361 撞车）
```

```powershell
# 调试 CRT 是否随包（每个含 *_d.exe 的目录都应有 5 个 DLL）
Get-ChildItem <runtime>\bin -Recurse -Filter '*_d.exe' | ForEach-Object { $_.DirectoryName }
Get-ChildItem <runtime>\bin\certserver\MSVCP140D.dll,<runtime>\bin\_GUARD\MSVCP140D.dll -ErrorAction SilentlyContinue
```

MySQL 端口三者一致：`runtime\my.ini` 的 `port=`、控制台「数据库」页、`bin\globalconfig\area_config.local.lua` 的 `dwDBPort` / `dwLogDBPort`。

**Guard / 区服日志目录（`bin\log`）可写**

- 各 C++ 服在 `runtime\bin\log\YYYY_MM_DD\` 写日日志；Guard 在磁盘低于 `nLogCleanThreshold`（默认约 16GB 可用）时异步删除**最旧**的 `bin\log\YYYY_MM_DD` 目录。
- `guard_files::log_root` 要求 `bin\log` **已存在且为目录**（不会自动创建根目录）；清理失败时会 `REPORT()`，而 `g_ReportLog()` 又要在 `szReportAbsolutePath`（推荐 `runtime\reports`，配置里为相对 `bin\` 的 `..\..\reports`）下建目录写 `report.log`——路径不存在、只读或仍指向开发机 `D:\1.05\...` 时会出现「failed to clean log folder … report.cpp line 45」约每 10 秒刷屏。
- **云服解压后勿对整包勾选「只读」**；至少保证 `runtime\bin\log`、`runtime\reports` 对运行账号可写。
- 出包：`Build-CloudReleaseBundle.ps1` 会预建 `bin\log\<当日>`、`reports` 并去掉只读属性，且把 `guard_area.local.lua` / `area_config.local.lua` 里的上报路径改为 `..\..\reports`。
- 启区：`control.py start` 在拉 cert/guard 前调用 `ensure_runtime_bin_log()`（控制台 `Templates\control.py` 已带）。

云服**已解压旧包、尚未重下整包**时可手工：

```powershell
cd C:\CQYH2\ws-release-20261201-v2\runtime
$day = Get-Date -Format 'yyyy_MM_dd'
New-Item -ItemType Directory -Force -Path "bin\log", "bin\log\$day", "reports" | Out-Null
attrib -R bin\log\* /S /D
attrib -R reports\* /S /D
# 若 guard 仍报 report.cpp:45，把 guard_area.local.lua 与 area_config.local.lua 的 szReportAbsolutePath 改为 ..\..\reports
python control.py stop; python ws_runtime.py start
```

**调试版原生服（`*_d.exe`）与 MSVC CRT**

- 候选包里 `certserver`、`bin\_GUARD`（guard）、`gmserver` 等仍为 **VS2022 调试构建**（`certserver64_d.exe`、`guardserver64_d.exe` …）。
- 干净云 Windows **不会**自带 `MSVCP140D.dll` / `VCRUNTIME140D.dll` / `ucrtbased.dll` 等；只上传 exe 会在数秒内退出 **3221225781**（`0xC0000135` STATUS_DLL_NOT_FOUND）。
- 出包前在开发机对 baseline 执行：`Stage-RuntimeDebugDeps.ps1 -RuntimeRoot <runtime>`（`Build-CloudReleaseBundle.ps1` 会自动调用），为 `runtime\bin\**\*_d.exe` 所在目录补齐 5 个调试 CRT DLL。
- **云服日常**：上传 `热补丁-最新` + `Apply-Hotfix.ps1`（含 CRT DLL 与 guard 上报 lua）；**整包 zip** 仅新机房或大版本。
- `nameserver64.exe` 等为 Release 构建，依赖系统已装的 VC++ 2015–2022 **发行**运行库（非 `*D.dll`）。

**常见误操作**

| 现象 | 含义 | 处理 |
|---|---|---|
| 退出码 **3221225781** / `0xC0000135` | 某原生服进程目录缺 DLL | 看控制台日志里 **具体服务名**（guard/cert 等），整目录覆盖对应 `runtime\bin\...` |
| 账号服已成功，guard/cert 失败后弹「清理残留账号服」 | 控制台旧版误把 DLL 失败当账号端口问题 | 更新整包内控制台；**勿**因 guard 失败强杀账号服 |
| cert 已监听 8111，guard 仍 3221225781 | guard 目录缺 CRT，不是 cert 也不是账号服 | 覆盖 `runtime\bin\_GUARD\`（含 5 个 `*D.dll`） |
| **GT 秒退**：`gateserver.cpp:86` / `_InitServer() line 316` / `GT has exited`；随后 `gt_session_mgr.cpp:103` UnInit 断言 | **不是** Manage/GD（8810）或 MS 未就绪；失败点在 **WS 监听器 `Open()`**（`ws_connection.cpp` 读 `bin/ws-compat.ini` 后绑定 `ListenAddress:ListenPort`） | ① `ListenAddress` 必须是 **本机网卡可绑定 IP**（与 `runtime-layout.json` 的 `ws_endpoint` 主机一致；**不能**只写弹性公网 IP）；② `18701` 未被其它进程占用；③ GT 工作目录为 `runtime\bin`，须存在 `ws-compat.ini`、`equipment-template-ids.txt`、`ws-teleport-link-map.txt`；④ `Area`/`Group`/`BackendKey`/`BackendPort` 与 `private/appsettings.json` 一致。开区控制台「保存入口」会同步 layout、appsettings 与 **`bin/ws-compat.ini`**（v2 热补丁控制台起）；旧包需手工改 ini |

开区顺序：停区 → 清理/覆盖 `runtime\account` + 控制脚本 → 确认端口 → 控制台一键部署账号服（从 Bundled）→ **保存入口（同步 ws-compat.ini）** → 确认 `runtime\bin` 已 staging → `ws_runtime.py start` 或控制台启区。

### 11.4 日常热补丁 vs 云服整包

| 场景 | 脚本 | 上传什么 |
|---|---|---|
| **日常修 bug / 控制脚本 / CRT / 账号三文件** | `Build-Hotfix.ps1` | `releases\...\热补丁-最新\`（小） |
| **新机房 / 首次部署 / 要带 data\mysql** | `Build-CloudReleaseBundle.ps1` | `releases\...-云服整包\`（大，zip） |

**热补丁（默认）**

```powershell
& 'D:\1.05\开区管理控制台\发布\Build-Hotfix.ps1' `
  -BaselineRelease 'D:\1.05\releases\ws-release-20261201-v2'
# 自动 Stage-RuntimeDebugDeps + 拷贝修复清单 -> ...\热补丁-最新\
```

**云服整包（大版本）**

```powershell
& 'D:\1.05\开区管理控制台\发布\Build-CloudReleaseBundle.ps1' `
  -BaselineRelease 'D:\1.05\releases\ws-release-20261201-v2' `
  -SelfTest
# 输出：D:\1.05\releases\ws-release-20261201-v2-云服整包\
```

整包生成后：检查 `先看这里.txt`、调试 CRT；**仅**在新机房或要大版本时压缩整包上传。已有 `C:\CQYH2\ws-release-...` 时用热补丁即可。

**相关模板**

- `releases/ws-release-20261201-v2/SERVER_COPY_LIST.txt`：热补丁清单与禁止项
- `releases/ws-release-20261201-v2-云服整包/先看这里.txt`：整包开箱说明
- `开区管理控制台/发布/Build-Hotfix.ps1`、`Apply-Hotfix.ps1`：生成与应用热补丁

## 参考入口

- `Server/CMakePresets.json`、`Server/cmake/CQYH.cmake`：构建与输出名。
- `Server/Tools/WsRuntime/README.md`：生命周期、布局及准备边界。
- `Server/Tools/WsAccountServer/README.md`：账号协议与私有配置。
- `Server/Tools/CommerceAudit/IMPLEMENTATION.md`、`Server/Tools/TalentAudit/DEVELOPMENT.md`：存档与交易部署边界。
- `Documentation/WS_CURRENT_PROGRESS.md`、`WS_FINAL_TASK_CHECKLIST.md`：最新已验收范围。


## 2026-12-02 Gate增量链接基线校验

不得仅凭构建目录存在就复用历史tlog/对象。Server/build/vs2022的Release部分对象仍是11月27日，与12月1日v2已发布Gate不一致；12月2日误链曾导致GM、删除角色回归。复用前必须先校验构建树原EXE哈希等于被替换基线。本轮正确树release-publish-20261201-v2原Gate C47A0D7C...与目标一致，再重编所改对象并私有链接。协议单测通过不能替代完整进程联机：发布Gate至少用自建角色覆盖建角/入场、正常GM（保持权限）、钱包全量/变化、删除恢复及正常保存重登。本轮最终59A3D859...已走这组真实链。完整证据见WS_CURRENT_PROGRESS最新段。

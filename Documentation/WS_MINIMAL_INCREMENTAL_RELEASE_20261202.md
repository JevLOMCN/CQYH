> 2026-12-02 后续修订：当前用户选择直接文件覆盖，不要求运行脚本增量包。下文脚本流程保留为历史工具说明。最新修复、账号8008/后台8012、已撤回Gate、精简快照shop619条阻断及发布步骤，见同目录《WS_RELEASE_FIXES_AND_NEXT_PUBLISH_20261202.md》。精简目录尚不能因旧检查记录就认定可直接发整包。

# 精简目录与增量发布规范、清档修复记录

日期：2026-12-02。当前分支保持 `codex/ws-sync-105`，不切分支，不覆盖 Cursor 其他修改。

收尾状态：D盘恢复后已重新检查增量工具，7项离线用例通过。`console-cleanup-20261202-01` 的9个变化文件已通过同一应用脚本合入本地精简目录；完整分发清单已刷新，空数据库目录仍为0文件，未启动服务。增量ZIP位于 `D:\1.05\releases\incremental\console-cleanup-20261202-01.zip`；本地合入备份移至 `D:\1.05\compat-audit-20261202\minimal-promote-backups`，没有混入精简发布目录。该补丁为控制台EXE明确登记了已交付的两个中间版本SHA，不接受未知修改。

## 固定发布落点

- 新服务器空服发布基线：`D:\1.05\releases\CQYH-Server-Minimal-20261202`。
- 后续功能更新默认合入这个精简目录，同时单独生成增量补丁；不再要求每次重新上传整服，也不能只留下单独热修复EXE而不回收进发布基线。
- 本地精简目录是**分发文件快照**，不是已完成联机验收的运行实例。新服仍需按其中《新服部署说明.md》初始化；已有服务器绝不能为了更新而再次初始化、清档或重建datadir。
- 服务器上的发布根是包含 `runtime`、`data`、`开区管理控制台` 的那一层。例如 `C:\CQYH2\ws-release-20261201-v2`，不是外层 `C:\CQYH2`，也不是 `runtime`。

## 本轮两项清档修复

### 目录检查误用写入格式校验

现象：环境诊断通过，但清档报“MySQL数据目录不属于本区”。

根因：`DbConfig.LoadMysqlIni` 把正斜杠转为Windows反斜杠；清档却调用 `PathValuesMatch`。该函数用于确认**写入my.ini的原始文本**没有反斜杠转义风险，所以合法读取结果也必然失败。

修复：新增 `MysqlIniFix.SameDirectory` 和 `CheckDataDirectory`，环境诊断与清档共用。目录判断兼容正反斜杠、大小写、末尾分隔符及已存在目录的真实路径。目录不存在或实际属于另一分区仍会拦截，并显示当前值、期望值和配置文件位置。原 `PathValuesMatch` 保留给写入格式检查，仍要求my.ini使用安全正斜杠，避免MySQL把 `\r` 等视为转义符。

证据：`MysqlDataDirectoryTests` 四项针对性离线检查通过；没有执行清档。

### mysqldump不支持连接超时参数

现象：备份阶段报 `mysqldump: [ERROR] unknown variable 'connect-timeout=5'`。

根因：`MysqlMaintenance.Run` 把mysql客户端参数无差别传给mysqldump，配套mysqldump不接受 `--connect-timeout=5`。

修复：公共参数只包含两个工具都支持的连接、认证及编码选项，`--connect-timeout=5` 仅传给 `mysql.exe`。备份失败仍中止，不允许绕过备份直接删数据。

证据：通过**生产 `MysqlMaintenance.Run` 方法**调用实际mysqldump，只读导出 `cqyh_name`、`cqyh_names` 两库结构成功，18746字节；未导出玩家行，未删除数据，未启停服务。夹具与结果位于 `D:\1.05\compat-audit-20261202\dump-hotfix`。

这两项已编入 `D:\1.05\releases\ConsoleHotfix-Dump-20261202\开区管理控制台.exe`，本次回收进精简目录。之前控制台功能的9项离线检查不等于清档已在真实服通过；目标服务器上的真实清档、建区及GUI效果继续由用户验收。

## 后续每次功能更新的流程

1. 保持当前分支，记录构建来源与已有修改；只构建受影响程序，不重复已经通过且没有受影响的玩法矩阵。
2. 把构建产物放在独立的输入目录，不直接覆盖正在运行的服务器，也不把带账号密码的整个运行目录当作输入。
3. 在映射JSON中明确“构建产物相对路径 → 精简目录相对路径”。先生成补丁，生成时读取精简目录当前文件哈希作为旧基线；**不能先覆盖基线再生成补丁**。
4. 对新增功能做必要检查，记录构建、离线、真实联机、GUI分别通过了什么；不要把打包通过写成游戏验收。
5. 用同一个补丁应用工具将补丁合入本地精简目录，再刷新分发清单。这样交付增量包与下次整包的新程序一致。
6. 上传增量目录或ZIP；用户先关闭/正常停止受影响程序，执行预检，再应用；仅验收变更涉及的功能。

构建机如不是管理员，可使用 `promote-distribution --root <精简目录> --package <补丁目录> --backup <外部备份目录>` 更新发行文件。此命令仅接受显式分发快照，且要求没有数据库初始化标记、data下没有任何文件；不适用于任何已初始化实例。目标运行服仍使用管理员PowerShell应用脚本。测试模式flag属于本区开关配置，禁止增量覆盖。

相关文件：

- `Server/Tools/Release/incremental_release.py`：生成文件映射补丁和精简目录SHA清单。
- `Server/Tools/Release/Apply-IncrementalPatch.ps1`：目标服务器预检、备份、按哈希应用及失败回滚。
- `patch-manifest.json`：每个文件的相对路径、旧SHA、新SHA、大小；不含私有密码。
- `payload/`：仅变化或新增的文件；没有改变的文件不重复上传。

### 构建机命令

映射示例：

```json
{
  "files": [
    {"source":"开区管理控制台.exe","target":"开区管理控制台/开区管理控制台.exe"},
    {"source":"Templates/hide_service_windows.py","target":"开区管理控制台/Templates/hide_service_windows.py"}
  ]
}
```

以下为示例，输入目录和补丁版本号应换成当次实际产物：

```powershell
python Server/Tools/Release/incremental_release.py stage `
  --source D:/Build/ConsolePublish `
  --baseline D:/1.05/releases/CQYH-Server-Minimal-20261202 `
  --mapping D:/Build/console-files.json `
  --output D:/1.05/releases/incremental/console-YYYYMMDD-01 `
  --id console-YYYYMMDD-01 --scope console --zip

# 本地精简目录合入；不会启动任何服务
powershell -NoProfile -ExecutionPolicy Bypass `
  -File D:/1.05/releases/incremental/console-YYYYMMDD-01/Apply-Patch.ps1 `
  -TargetRoot D:/1.05/releases/CQYH-Server-Minimal-20261202

python Server/Tools/Release/incremental_release.py snapshot `
  --root D:/1.05/releases/CQYH-Server-Minimal-20261202 `
  --label console-YYYYMMDD-01
```

### 服务器应用

```powershell
# 先预检：只读，不覆盖文件
powershell -NoProfile -ExecutionPolicy Bypass -File .\Apply-Patch.ps1 `
  -TargetRoot C:\CQYH2\ws-release-20261201-v2 -CheckOnly

# 预检通过后应用
powershell -NoProfile -ExecutionPolicy Bypass -File .\Apply-Patch.ps1 `
  -TargetRoot C:\CQYH2\ws-release-20261201-v2
```

控制台补丁只需关闭旧控制台，不要求停整个游戏服。涉及 `runtime/` 的补丁须先正常停止该区全部服务，以管理员运行应用脚本。脚本本身不会自动停服、杀进程、启动游戏或执行SQL。

旧哈希匹配才允许覆盖；新哈希已匹配则跳过，重复执行不会重复修改。其他哈希说明目标被另外修改、补丁基线不对或补丁漏装，必须核对并重新合并，不能强行覆盖。部署失败会尝试恢复已改文件；若文件被锁导致回滚失败，会指出文件和备份位置，需要人工处理。

备份和实际应用清单位于目标根的 `patch-backups/<补丁ID>-时间`。`FILE_MANIFEST.json` 记录本地分发基线，不能用它断言初始化后的私有配置也应保持原哈希；服务器的程序更新以补丁清单及应用记录为准。

## 禁止自动覆盖的文件

- `data/` 全部玩家及数据库内容。
- `runtime/private/`，以及mysql-admin.cnf、credentials.json、my.ini、runtime-layout.json、launcher.json、Python路径标记。
- `runtime/bin/globalconfig/` 的本区基础配置；Guard本区配置、ws-compat.ini、NameServer INI、Login票据配置。
- 控制台 `console.json`、`zones.json`。
- 日志、缓存、备份、PID和生命周期状态文件。

这些文件如有必要改动，应提供字段级迁移说明或独立的候选合并，不装进普通增量覆盖。技能、NPC、商城、地图等玩法数据可列入增量，但目标必须仍匹配旧哈希；用户自定义过的爆率/商品不能被静默覆盖。

数据库结构升级另做经过审核、可识别已执行状态的迁移；本工具不会执行SQL、DROP、TRUNCATE或新区初始化。协议、结构或消息尺寸发生耦合时，应将需要同步版本的GS/Gate/Manage及依赖作为一套补丁发布，不能因为单文件能编译就只发其中一个。

HTTP工具目前单独发布在 `D:\1.05\httpServer\发布-IP修复版-20261202`，不是游戏服务运行必需文件；需要整合时显式加入可选工具映射，不把HTTP公网地址混入游戏的本机监听配置。

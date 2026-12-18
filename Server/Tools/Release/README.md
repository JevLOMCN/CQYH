# WS Release 发布辅助

完整手册：`Documentation/WS_RELEASE_AND_SERVER_OPERATIONS.md`。

`prepare_release.py`只组装新候选目录，不停止/启动服务，不导入数据库，不覆盖运行实例。它物化当前运行目录junction，替换七个真正的Release程序，保留已有证书服/Guard，适配控制器及包内任务/地图来源校验。

```powershell
& '<Python3绝对路径>' Server/Tools/Release/prepare_release.py `
  --runtime D:/1.05/server-runtime-ws `
  --build D:/1.05/1.05CQYH/CQYH/Server/build/release-publish-20261201 `
  --account-publish D:/1.05/releases/ws-release-20261201/account `
  --output D:/1.05/releases/ws-release-20261201/runtime `
  --allow-private-config-copy
```

输出含私有账号/数据库/后端配置，禁止加入Git或公开HTTP站；manifest只保存在仓库外。初始my.ini仍指原数据库：**不得直接同时启动候选与原服**。维护窗口内正常停原服，再冷复制完整datadir到候选独立数据目录并修改候选my.ini的datadir，才能进行隔离数据验收。

目标机迁移仍需调整IP、账号/数据库/Guard绝对路径、Python位置等；本工具是当前Windows运行布局的组装器，不是通用远程安装器。目标目录必须不存在，失败半成品保留排查，不自动删除重试。

`Invoke-ReleaseAcceptance.ps1`负责正常停原服、冷复制数据库、启动候选、运行`probe_release_smoke.py`、正常停候选并恢复原服。必须显式`-WindowConfirmed`；`-ReuseDatabaseCopy`只复用已停止的自有验收副本，不自动覆盖已有数据。诊断依赖SourceRuntime现有WS探针模块，适用于本机构建环境；目标服务器可直接使用正常客户端验收。

2026-12-01实际结果：七核心Release、账号self-test、三项Release协议CTest、READY、自建1569登录/分线/正常保存重进均通过，原服恢复READY。详`Documentation/WS_RELEASE_ACCEPTANCE_20261201.json`。Windows MySQL监听可能属于启动进程的子进程；探针同时检查候选映像路径和父子关系，不单凭PID不等判错。辅助Guard/证书服保留已有组件，不宣称它们由本轮Release重编。

## 增量发布与云服整包

完整流程见 `Documentation/WS_RELEASE_AND_SERVER_OPERATIONS.md` **第 11 节**（增量改哪些目录、验收、`CQYH2` 同步、`runtime\account` 三文件、整包目录规范、自检清单）。

从已验收 baseline 生成可压缩的「云服整包」：

```powershell
& 'D:\1.05\开区管理控制台\发布\Build-CloudReleaseBundle.ps1' `
  -BaselineRelease 'D:\1.05\releases\ws-release-20261201-v2' `
  -SelfTest
```

输出路径约定：`D:\1.05\releases\ws-release-YYYYMMDD-vN-云服整包\`。云服增量文件列表模板：`releases/ws-release-20261201-v2/SERVER_COPY_LIST.txt`。
# 2026-12-02：后续发布默认采用精简目录和增量包

规范及清档修复记录见 `Documentation/WS_MINIMAL_INCREMENTAL_RELEASE_20261202.md`。

更新时先用 `incremental_release.py stage` 对独立构建产物与精简基线生成哈希补丁，再用补丁内 `Apply-Patch.ps1` 合入本地精简目录并用 `snapshot` 刷新清单。目标服务器应用同一份补丁；先 `-CheckOnly`，再应用。已有玩家服不重新初始化，不覆盖私有配置和数据库。脚本不自动启停服务或执行SQL。不要在生成增量前先覆盖基线。


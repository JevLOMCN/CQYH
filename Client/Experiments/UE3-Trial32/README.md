# UE3 Win64 客户端联调记录 · Trial 32

## 适用范围

本目录保留 2026-12-18 的原生客户端编译实验。目标是让现有 cooked 资源与 1.05 的 C++ 类布局、界面、登录和场景消息配合工作。实验已链接出 Win64 Shipping 程序，记录到登录地图，但运行期间反复出现访问异常。正式登录器仍使用已验收的游戏主程序。不要把试验程序放进客户端更新清单。

## 先看哪些文件

- `Src/` 是相对 `Client/client/UE3/Development/Src` 的源码覆盖集。包括 Core 的加载、对象和 GC 处理，Engine 和 GFxUI 的显示调整，以及 MMOGame 的类声明、仓库、登录、角色选择和网络适配。主树也保留了早期 GC、仓库分页和背包交换检查，合并时先看差异。
- `changed.txt` 来自当时的归档脚本，列出当轮变更。复现应按 `sources.json` 核对所有输入。82 份源码在仓库中，另需本地的 `Core/Inc/SwvenTables.inc`，只记录摘要。脚本不会生成或下载它。
- 原始归档在工作区 `compat-audit-20261218/ue3/未发布-原生启动联调/trial32/源码及验证.zip`，SHA-256 为 `5f4e7d3161b1b9bdd7d9e4a450ab02fccfd319e0aadb1e01c9fc712f5aca9a3f`。包含当时的试验脚本和更多日志。实验 EXE 的 SHA-256 为 `d71065c3cdf1d02a62a4a6d04ddb7468e46a4a6e200f7a395e69d43ae19a5909`。

## 重建

1. 从本目录执行 `python verify.py`。它只读核对 82 份源码。使用完整的本地 UE3 工作副本，保留原有第三方库、生成文件和 SDK。不要直接覆盖开发主树或运行中的客户端。
2. `build.cmd` 使用历史路径 `%TEMP%\CQYH-V91-Shipping\Client\client\UE3`。如仍有这套工作树，先运行下方检查。若需重建，在独立副本中准备依赖，手动审核并合入 `Src` 中的相对路径。临时目录可能被清理，应在本机另存必要输入。
3. 核对 VS 2022 Community、MSVC 14.43、wxWidgets 3.2.12 和 `Development/Intermediate/UnrealBuildTool/Shipping/UnrealBuildTool.exe`。本仓库的 `Client/Build-Client.ps1` 可作工具链参考，参数与这里的 Shipping 目标有差异。
4. 在本目录的 PowerShell 执行以下命令。历史批处理会写入指定名称的日志，请使用新名称。

```powershell
$ue = Join-Path $env:TEMP 'CQYH-V91-Shipping/Client/client/UE3'
python verify.py --tree "$ue/Development/Src"
if ($LASTEXITCODE) { throw '先解决源码差异' }
.\build.cmd rebuild33
if ($LASTEXITCODE) { throw '检查 rebuild33.log' }
Get-FileHash "$ue/Binaries/Win64/MMOGame-Win64-Shipping.exe"
```

## 验证与后续排查

原日志 `build32.log` 记录 UBT 用时 27.40 秒及链接警告。布局报告 `trial32-result.txt` 统计 547 个类型、6053 个匹配偏移、0 个已配对偏移差异、5 个未匹配字段，详见 `trial32-difference.tsv` 和 `trial32-sizes.tsv`。例如 MMOPlayer 两侧尺寸为 3560 和 3568，不能从匹配偏移推断整个布局相同。

阶段记录为 login map。Tick 日志出现 `c0000005`，包括位置 `6ce1c` 与 `1364d2c`，试验进程最终状态为 4294967295，退出原因未定。先用同一次构建的符号排查首次异常与 5 个缺项，再验证选角、进图、属性、仓库跨页交换、切图、退出及重登。保留原版客户端作对照。此次归档仅复核源文件和现存试验树哈希，未重新编译整个引擎或完成游戏验收。

# 七职业玩家登录器 V9.8.10

2026-12-20 的对外版本，沿用原目录名。此目录保存登录器、运行组件 C# 源码、更新工具和重建输入摘要。另一个目录 WS-20261214-SevenLauncher 是较早的回归快照。UE3 原生编译实验另见 [Trial 32](../../Experiments/UE3-Trial32/README.md)。

## 从源码重建

Windows x64、PowerShell 7.2 以上、.NET 8 SDK、Obfuscar 2.2.50。工作区现有输入路径见下方。本地输入应保留在仓库外，包含版本参数、客户端资源、运行包、VC++ 安装程序、StormLib 和工具缓存。缺少时请从该批次的可信备份恢复。签名私钥不属于构建输入。

```powershell
$source = 'D:\1.05\compat-audit-20261220\full-release\player\login-dotnet8'
$out = 'D:\1.05\launcher9810-rebuild'
.\Prepare.ps1 -InputRoot $source -Destination $out
$env:RuntimeFrameworkVersion = '8.0.15'
Push-Location
try { & "$out/login-dotnet8/publish.ps1" } finally { Pop-Location }
dotnet publish "$out/Publisher/Check/Check.csproj" -c Release -o "$out/Publisher/发行工具/检查"
```

Prepare 检查 inputs.json 的 193 个依赖并复制到全新工作目录，避免把本机配置写入 Git。运行包内的 130 项由 publish.ps1 核对。SwvenAdapter/Runtime 的改动需另行重建内层组件并更新 bootstrap.zip 和 bootstrap.manifest.json。当前发布流程使用已经核验的组件包。检查程序保留当时的独立 CloudInstall 实现，用于清单验签和公网抽查。

原始玩家 EXE 的 SHA-256 为 `4109B9B1E89C6CE85BC34C130984701020BA875A72BA88416E89FAFF908EB6BA`。重新混淆打包的字节可能不同，应重新验收、使用更高版本和新签名，不能沿用原版清单。

## 发布补丁

本版签名清单批次为 1797759004413，包含新版 Launcher.exe、CQYHData/bootstrap.zip 和 MMOGame/CookedPC/00035.pak。发布工具源码在 Publisher。复建工具时需恢复已发布.json、云地址设置.json、同级的同步到网站/cloud.json 及授权账户的签名环境。不要把这些配置或签名材料上传到源码仓库。

1. 在补丁输入下按游戏相对路径放本次变更。如 MMOGame/CookedPC/00031.pak。运行生成补丁.cmd。普通更新以整个文件为单位。更换登录器时用生成更新.ps1 的 -Launcher 传入高版本 EXE。
2. 先上传待上传/cqyh/数字批次目录至共享目录的 cqyh 下，保留原批次。确认上传完毕后覆盖根目录 cqyh-update.json，不能手改签名清单。
3. 运行检查蓝奏并归档.cmd。检查成功后再移走本次输入文件。归档保留上一份清单。已接受新批次的客户端拒绝旧版本清单，回退资源也应生成更高批次。

## 验收与限制

首次启动计算文件摘要。后续按清单摘要、长度和修改时间复用缓存。旧客户端实际升级时复用 426 项，只补齐缺少的 CQYHData/bootstrap.zip，随后 427 项全部通过。登录器自更新和客户端更新分开执行。

- 00040.pak 内 GamePlayData.upk 的 MartialRoadMap.RequireLevel 由 45 改为 99。仅匹配已知基础包时应用单字节修改，校验原包、备份和结果。已进图确认按钮隐藏，尚未验证 99 级角色的显示。
- 00045.pak 的客服和充值菜单会在进区时写入。校验端按模板重建两段菜单并检查包内其余内容。已验证进区后重启不重下，另测了损坏样本与清单变更。后续更新这两个包应同步审查 SwvenBootstrap、SwvenCppAdapter 和 CloudInstall。

后续七职业版本请参阅[时装资源发布注意事项](时装资源发布注意事项.md)，核对 00035.pak 和内置资源的交付范围。

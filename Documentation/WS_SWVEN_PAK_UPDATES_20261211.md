# 登录器 PAK 包内单文件更新（2026-12-11）

新版 v9 保留普通文件、ZIP 更新，新增指定 PAK 和包内路径的更新。客户只需替换一次 JinlinLauncher.exe；以后修改 item.txt 等文件，只上传该文件并修改线上 list，无需再上传完整 PAK。客户端根目录仍取登录器所在目录，密钥内置，不另发 keys 或打包工具。

## list 写法

在 `[更新列表]` 中添加：

```ini
; 以下为真实、未修改 item.txt 的样例，当前注释关闭，不执行更新
; http://127.0.0.1:8080/http/patch-examples/item.txt|pak:MMOGame/Config/00000.pak|item.txt|A93FA89C5706386660147D7A5E20FCD3|plain
```

五列依次为：下载地址、`pak:`加客户端内 PAK 相对路径、包内文件路径、下载文件的 MD5、输入格式。每个包内文件占一行；同一 PAK 的不同文件可以写多行，登录器合并到同一副本后提交。

- `plain`：下载文件是解密后的原始内容，登录器按包内文件名选表，自动加密后写入 PAK。保留编辑器导出的原始编码；Config 文本通常为 UTF-16LE，部分没有 BOM。此模式不进行文本编码转换。
- `cipher`：下载文件已经是加密后的包内数据，原样入包，避免再次加密。MD5 同样填写上传文件的 MD5。
- 包内路径可有子目录，如 `Effects/Example.upk`；必须填写实际条目名，不能把物理磁盘路径当包内路径。

当前本机 HTTP 服务实际读取 `D:/WSCY/http/list.txt`，已加入上述注释。`D:/1.05/httpServer/发布-IP修复版-20261202/http/list.txt` 发布模板也已同步。原有区服、账号服及链接内容保持。示例文件在两处 HTTP 目录的 `patch-examples/item.txt`，也随发布目录提供。该样例是原数据，不代表一项新玩法修改。

## 下次发布

1. 在编辑器中从正确 PAK 导出需要修改的文件，编辑并保留原编码；选择 `plain`。若导出的是已加密数据，则选择 `cipher`。
2. 上传单个文件到 HTTP 更新目录，先确认其下载地址能访问。
3. 计算上传文件的 MD5，例如 `Get-FileHash -LiteralPath '.\item.txt' -Algorithm MD5`。
4. 复制样例，改下载地址、目标 PAK、包内路径和 MD5，删除行首分号后生效。每次修改文件都重新计算 MD5。
5. 玩家退出游戏，运行新版登录器检查并执行更新。相同内容不会重复下载；旧版登录器不识别 `pak:` 格式，首次启用前先发新版登录器。

`127.0.0.1` 仅用于当前本机测试。正式外发时，登录器内置的 ListUrl 和 list 中的补丁地址都应使用实际公网 HTTP/HTTPS 地址；本次未修改远程服务器。

## 完整性和恢复

下载通过 MD5 后才写入临时 PAK 副本，写后关闭并重新打开，校验包内内容；全部成功后备份并替换原包。一次事务中的后续提交失败会回退先前文件。同一 PAK 不允许同时进行整包更新和包内更新；重复包内目标、越级路径、内部索引条目、下载校验失败、目标并发变化会拒绝。

备份位于客户端根目录 `.launcher-update-backups/<时间及标识>/`，按原相对路径保存，附 transaction.json。恢复时先退出游戏和登录器，成套恢复该事务中列出的文件及配置 PAK 的本地更新记录；若记录原先不存在，则移除此次新增记录。不要只恢复一半。此机制不宣称断电时多文件原子提交。

Config PAK 更新会同步 `.launcher-update-state/config-pak.json` 的精确包哈希，避免下一次启动被内置基线包覆盖。辅助组件还会验证 scene.txt 与当前编译的地图目录一致，并将已验证的精确包身份交给原生适配组件继续检查。scene.txt 内容变化需要配套地图适配，当前版本会明确拒绝不兼容变更。Shipping 版本检查保持。

当前仅支持此 swven 客户端的 MPQ PAK 和已内置的资源密钥，不是任意游戏 PAK 通用工具。目标 PAK 必须已存在，单条包内文件限 512 MB；本地还需有 PAK 副本及备份所需空间。

## 本次交付与检查

- 发布目录：`D:/1.05/releases/Swven-SingleLauncher-20261211-v9-pak`。客户文件目录只有 JinlinLauncher.exe。
- EXE SHA256：`5C5C7A6331B578F3C9CEBEAF2089D49FA718A0E2D17D2B03065810B8A9818110`。
- 已替换 `C:/CQYH/swvenClassis/JinlinLauncher.exe`；旧 EXE 备份在 `D:/1.05/client-archives/swven-pak-updater-20261211-143120`。实际客户端 PAK 仍为 `8082AF6956F18AB5156E8BF917D6415270C4DCBF0F7E64F5E8A69D50B289D7A6`，本次未对它执行样例更新。
- Native、辅助组件、单 EXE Release 构建成功。隔离副本 388 项断言通过：多成员合并、已有成员替换、新成员、明/密文、其他成员不变、不重复下载、MD5/并发拒绝、保护场景拒绝、提交失败原包回滚、旧单文件和 ZIP 兼容。
- 使用实际内置 bootstrap 检查：更新过的 PAK 被接受且不覆盖，无记录的未知 PAK 拒绝，原始密钥不释放到缓存。
- 实际 HTTP list 已确认：原一个区服、零条生效更新，注释样例可解析，示例 URL 下载内容 MD5 正确，已安装 EXE 哈希匹配。

本次没有启动游戏或重启任何服务；游戏内验收留给用户。未重复已接受的 Logo、标题及开门性能测试，未操作远程服务器，未提交 Git。

主源码在 `D:/login-dotnet8`；构建、测试、修改前源码和证据在 `D:/1.05/compat-audit-20261210/swven-login/pak-update-20261211`。源码补丁及 StormLib 构建依赖随发布资料保留；私有密钥沿用构建机输入，不随资料发布。

## 发布 CMD 入口已同步

`D:/login-dotnet8/publish.cmd` 已改为调用 `Publish-CppLocal.ps1`，按“编译 helper → 重建内置 bootstrap → 编译单 EXE”顺序生成，默认输出 `D:/login-dotnet8/dist-cpp-single/JinlinLauncher.exe`。ListUrl 默认读取 LauncherBuild.props，可用参数覆盖：

```bat
publish.cmd
publish.cmd -ListUrl "https://你的列表域名/http/list.txt"
publish.cmd -CheckOnly
```

不再调用旧 publish.ps1，不自动覆盖客户端，不再额外发 SwvenHookLift.exe、launcher.json 或独立密钥。旧脚本仅作为历史文件保留，请使用 publish.cmd。Native DLL 沿用 SwvenAdapter/payload 中已编译的本轮版本；以后修改 Native C++ 时先重编对应 DLL，再执行发布。

构建机离线环境可显式传 `-RuntimeFrameworkVersion 8.0.15 -RestoreConfigFile "D:\1.05\compat-audit-20261210\swven-login\NuGet.offline.config"`，这是当前已缓存构建输入，不是要求其他机器固定该版本。本次通过真实 CMD 的 `-CheckOnly` 检查了入口、参数传递、必要资源及输出目录，未再次执行编译或部署。

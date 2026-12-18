## 2026-12-11 登录器目录误选已修正，改为仅使用 EXE 所在目录

实际故障日志：旧版自动选到 D:/1.05/CQYH，走 Sdo，未进入新版适配链路。按用户最新要求，已从 D:/login-dotnet8 删除客户端目录按钮及目录选择处理，忽略历史偏好路径、JSON ClientRoot 和其他目录搜索，只使用登录器 EXE 所在目录；缺客户端时弹窗提示，版本不符拒绝回退旧启动。新版本服独立 swven-cpp.launcher.json，避免当前客户端旧 launcher.json 的其他入口污染连接。

已重新 publish 退出0，SHA核对后安装 C:/CQYH/swvenClassis/JinlinLauncher.exe，发布包 D:/1.05/releases/Swven-ExistingLauncher-20261211-v2。原 Launcher.exe、launcher.json 与游戏资源未覆盖。真实GUI已观察目录按钮移除，C++本地区正常，并打开新版账号登录框；实际日志确认根目录 C:/CQYH/swvenClassis。未输入用户密码，未声称该轮完整进场或Logo实播通过。旧D发布目录EXE被旧登录器窗口占用，未强杀；该版本已被v2替代。远程未操作，本地服务未启停，未Git提交。

## 指定源码登录器已接入（最新，以此为准）

用户已确认提权，并指定直接改造 D:/login-dotnet8。已保留原皮肤、区服列表、注册、更新功能，新增 SwvenCppAdapter 进程管道接入本服 Runtime；精确 Shipping SHA 分流在旧 IP 同步和账号认证之前，避免旧加密写入与短生命周期认证会话。ReleaseConfiguration 修正为程序安装目录读取 launcher.json，而非偏好文件所在 LocalAppData。原文件备份及 46 文件安装 SHA 清单在 compat-audit-20261210/swven-login/existing-launcher。

已直接从 D:/login-dotnet8 的项目完成自包含 publish，退出0。可运行包为 D:/1.05/releases/Swven-ExistingLauncher-20261211/JinlinLauncher.exe，SwvenAdapter 子目录必须随包保留；local-list.txt 只指定本机账号8011和本服10.0.144.46:18701，不连Cursor C#服或远程电信一区。源码中新增 Publish-CppLocal.ps1，后续发布自动携带适配组件和列表。原独立简版仅留备份，不是本次最终界面。

已观察真实GUI：原皮肤完整、C++本地区显示正常、客户端已启用、更新检查100%通过。提权窗口的工具点击未能打开登录框，未输入账号或声称完成本版GUI整段认证；保留窗口供用户直接操作。Logo修复及扫描优化已随Runtime带入，实际播放和新总耗时仍待验收。先前已通过的基础进场及后端生命周期证据继续有效，完整场景/NPC和其他玩法仍待适配。未重启任何服务端、未改真实玩家、远程未动、未Git提交。

# 2026-12-11 登录等待优化与图形登录器

交付目录：`D:/1.05/releases/Swven-Launcher-20261211`。本机已另安装独立目录`C:/CQYH/swvenClassis/本服适配登录器-20261211`，该位置可自动识别父目录客户端。入口为`永恒传奇登录器.exe`，`Runtime/Launcher.exe`为隐藏后台适配组件；自带.NET运行时。

## 功能

- 正常账号注册、登录、真实本服票据和新版客户端启动；不再依赖手工fixture命令或随机测试账号。
- 账号密码仅经本机stdin交给后台组件，不放命令行、不落配置；默认ClientDirectory为空，按登录器所在目录识别客户端，主动保存时支持相对路径。
- 真实6B删除/恢复/永久删除请求与回执，保留客户端本地删除码、服务端所属与DB状态检查，不以定时器伪造完成。
- Logo：原配置没有启用StartupMovies=logo；按1536字节multi密钥、MMOEngine.ini bucket0和当前宽交错格式最小修改用户INI，保留头和其他CP936字节，备份。不改PAK/密钥/原启动器配置。
- 角色/面板合并扫描，场景只读pass内缓存权限查询，属性首次完整校验后逐项重验三个元数据对象及Inner/Outer绑定。保留原生/字段/身份校验。
- 取消默认大段代码快照；调试时可显式启用CQYH_SWVEN_CAPTURE_CODE。若桥绑定/注入失败仍恢复临时IP.ini。

## 验证边界

真实自有账号API检查通过：注册35ms、登录2ms、创建155ms、软删除95ms、恢复17ms，再次软删除101ms；未碰现有玩家。报告在私有审计`launcher-account-lifecycle-smoke.json`。该报告证明后台真实回执，不替代GUI创建/删除耗时验收。

Logo helper已对实际用户INI做离线回转与幂等检查；原片92帧/29.97fps约3.07秒。恢复播放仍需下一次实际启动观察。新一批场景/属性缓存编译通过，具体耗时需新客户端日志，不能沿用上一版2.7/10/9秒当最终优化结果。

GUI已编译发布，当前Windows UAC手动确认/画面检查与用户实际登录验收待完成。完整NPC、其他角色与玩法协议不是本次已完成范围。远程服务器未动，当前分支codex/ws-sync-105，无Git提交。

## 维护源码

- `Client/Tools/SwvenLauncher/`：WinForms前端、连接设置、注册。
- `Client/Tools/SwvenLoginTrace/Launcher/`：stdin会话、真实账号协议、适配桥、Logo最小修复。
- `Client/Tools/SwvenLoginTrace/*.h/.cpp`：角色与场景适配、精确反射验证。
- `Client/Tools/SwvenLauncherSmoke/`：只针对随机自有测试账号的真实生命周期检查。

构建GUI和后台项目均为net8.0-windows。当前使用本机已有8.0.15运行时包离线自包含发布，未修改用户全局NuGet配置；离线配置只在私有审计路径。发布时两项目分别PublishSingleFile/IncludeNativeLibrariesForSelfExtract，后台放Runtime目录，另外附两适配DLL、777B新版协商表及原网络公钥JSON。不要打包Logs、DPAPI、票据、INI备份、私有抓包或obj/bin。示例launcher.settings.json不带固定客户端路径或账号密码。

# 单文件登录器发布说明（2026-12-11）

客户只需取得“客户文件/JinlinLauncher.exe”，放到受支持的 swvenClassis 客户端根目录，双击运行。根目录直接包含 Binaries 和 MMOGame；登录器不包含完整游戏资源。无需安装 .NET，也不需要另发 SwvenAdapter、keys、local-list.txt 或第三方 Launcher.exe。

当前列表地址：http://127.0.0.1:8080/http/list.txt 。这是本机测试地址，在其他电脑运行时 127.0.0.1 指向客户自己；正式外发前必须用公网列表地址重新生成。区服、账号服、官网继续由线上 list 下发，不使用本地列表兜底。

## 内置密钥和首次启动

密钥嵌入运行组件程序集，运行时从内存读取，不释放原始 swven_multi_tables.bin，不要求客户端存在 keys 目录。构建机原始密钥作为私有构建输入保留，不随客户文件发布。内置减少明文文件暴露，不能保证客户端程序里的密钥绝对不可提取。

组件自动释放到 %LocalAppData%/CQYHLauncher/SwvenRuntime/<清单SHA256>，按长度和 SHA256 校验，损坏时重新解包。组件来自 EXE 内置资源。账号密码通过继承的标准输入传给运行组件，不写入命令行或组件配置。

首次启动自动准备匹配的 MMOGame/Config/00000.pak，在缓存根目录 client-backups 保存原包；缺少 IP.ini 时生成默认入口。已匹配的 PAK 不重复修改，未知 PAK 拒绝覆盖。客户端根目录始终取登录器 EXE 所在目录，忽略历史路径。

支持 Shipping SHA256：084CECE9319D45D5DCD9702C79D7C78DC922C0ADE300C965ED1B32B5D058D26E。

允许升级的原 PAK SHA256：692F41304A7C868C074AEC779C5CA22DE64FE476EF06FBF9B8CABE3DAA82A7B6。

目标 PAK SHA256：BE42137B1186FCCDD9F4EA2E908CCCBC38989BC227584A5F105233F245D1DA82。

## 构建和本地安装

源码 D:/login-dotnet8。Publish-CppLocal.ps1 先发布运行组件，调用 New-SwvenBootstrap.ps1 封装9项白名单组件，最后生成单 EXE。正式发布用 -ListUrl 指定公网列表地址。构建需要 Windows .NET SDK、目标运行时依赖、Native payload 和私有密钥。

本次为自包含 win-x64 Release，离线使用本机缓存的8.0.15 runtime pack和NuGet.offline.config；这不是对其安全更新状态的声明。

已安装 C:/CQYH/swvenClassis/JinlinLauncher.exe，SHA256：A00358D8EB44EBB83515770B5A13305561564DA313D45A87E45A03C96B7FA7EC。

旧登录器、SwvenAdapter、keys、local-list.txt 已移到 D:/1.05/client-archives/swven-single-launcher-20261211-124229，原件保留。回退时先退出游戏和登录器，再恢复这四项。备份目录不发客户。

## 检查与验收边界

单 EXE 编译成功。实际运行同源 bootstrap，通过原 PAK 升级和备份、缺失 IP.ini 生成、无密钥文件解包、内置密钥解密及加密回写、重复启动幂等、缓存损坏修复、未知 PAK 拒绝并保持原文件。HTTP list 已读取成功。

本次没有重复此前用户已通过的登录、选角、进场和 Logo 验收。单文件打包后的完整游戏启动仍待用户验收，不把最小目录夹具检查称为完整干净客户端测试。全部玩法协议尚未完成适配。未重启本地服务，未操作远程服务器，未提交 Git。

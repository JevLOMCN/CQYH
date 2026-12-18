# 实际启动预加载优化与list窗口标题（v6）

## 改动

客户端标准UI配置原有61个PreLoad=TRUE界面。仅将25个非登录面板改为PreLoad=FALSE；HD配置对应23个（JourneyView、Consign原本就未启用预加载）。标准配置保留36个、HD配置保留38个预加载条目，覆盖提示、基础HUD和登录过程依赖。所有面板类、SWF路径、依赖列表和其他字段保留。使用客户端既有PreLoad开关，目标是将首次打开面板的加载工作移出开门前关键路径，不是禁用面板。

修改的包条目仅DefaultUI.ini和DefaultUIHD.ini；359条中其余357条字节不变，包括Logo和地图。已有用户MMOUIHD.ini同样只修改23行PreLoad布尔值，保留加密UTF16LE格式和所有其他内容。每次启动幂等处理，写前备份并防并发覆盖，未知用户配置格式不强行改写。

窗口标题取HTTP list所选行前两项：`本机|local1|本机一区|...`显示为`本机 - local1`。`本机一区`仍用于区服显示名称。标题只设置自己启动的游戏进程窗口，不处理对话框、软件Logo窗和其他程序。源代码接点为D:/login-dotnet8/Wushuang.Launcher/src/SwvenCppAdapter.cs、SwvenAdapter/Runtime/SessionRequest.cs与GameWindowTitle.cs。

## 版本与替换

客户仍只需一个JinlinLauncher.exe，密钥内置。允许从原始PAK 692F4130...和此前Logo版BE42137B...自动升级；未知PAK不覆盖。Native地图适配只更新精确包SHA/长度守界，地图目录及业务逻辑不改。

本地已成套替换C:/CQYH/swvenClassis/JinlinLauncher.exe、MMOGame/Config/00000.pak及当前用户MMOUIHD.ini。

备份：D:/1.05/client-archives/swven-startup-optimize-20261211-132546。回退时先退出游戏和登录器，恢复该目录中的JinlinLauncher.exe到客户端根目录、00000.pak到MMOGame/Config、MMOUIHD.ini到Documents/My Games/CQYH3D/MMOGame/Config。不要只回退EXE而保留不匹配的PAK。

EXE SHA256：9E090283A01767C748C255E088783F4A9A7B3312F57282F99A71F85099A83B37。

PAK SHA256：7CE5F6BD7BBF3C41A7A3A6FF2EAFF9EE86CEA8838C3319B4E8C4478482A4D9DB，长度26788947。

## 验证及边界

Native、helper、单EXE构建通过。检查覆盖两种已知PAK升级路径、缓存修复、未知包拒绝、内置密钥无需外部文件、中文/空格/改名目录识别，以及配置加解密回转、幂等、只改目标布尔值、其他行/条目不变。

基线run swven-20261211-130154-ea414b6f：CG完整约3.1秒，最长连续不响应约10.358秒，启动累计进程读取约1.826GB。当前仍待v6真实启动记录作比较；不把预加载条目减少比例冒充启动加速比例，不宣称首次打开所有延后面板已验收。冷/热缓存和机器负载会影响对比。REA完整EXE分析因330秒provider_timeout未得到完整原生调用证明；本轮依据已解密配置与真实加载日志，不将候选的全部按需UI行为称已证实。

v5转场呈现层保留，但它不是本轮减少加载工作的依据。实际时长、窗口标题及延后面板首次打开尚待GUI确认。HTTP列表仍为本机测试地址http://127.0.0.1:8080/http/list.txt，异地外发前须改公网地址。无服务器启停，远程服务器未动，无Git提交。

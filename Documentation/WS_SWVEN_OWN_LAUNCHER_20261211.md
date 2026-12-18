## 最新验收：Logo完整播放及开门衔接已通过

用户已明确确认“已经正常”，对应 swven-20261211-122525-ba221047 / PID16820。日志同时记录 all92 frames painted; visible cadence completed。独立预览也实际观察到正常Logo画面。此前闪现的v1/v2不能当通过；以本节的不透明双缓冲版为准。

最终实现保留原游戏解码流/声音/flags及主EXE.text完整校验；软件显示使用独立静音视觉流，在本游戏前台窗口可见后播放完整92帧，普通不透明NOACTIVATE工具窗、不依附临时viewport，内存DC双缓冲后一次BitBlt。只在本PID前台显示/切出隐藏，按实际成功绘制累计可见时长；原Esc键仍交给游戏，软件窗口仅检测当前按下，不消费输入。不能声称跨线程鼠标完整穿透，也不对原生GPU唯一根因作已解决声明。

开关仍为 SwvenAdapter/profile.ini 的 [Video] SoftwareLogoFallback=true。源码已同步 D:/login-dotnet8 与主仓库，发布包 Swven-OwnLauncher-20261211-v3。不要混搭旧Trace DLL或退回旧Profile。原 logo.bik/Shipping 文件SHA未变，远程及服务端均未操作。证据与备份见 bink-black-screen-20261211/ACCEPTANCE.json、accepted-evidence；本次无Git提交，完整玩法协议仍按总进度待办。

# 自有登录配置与 Logo、进场修复

源码：`D:\login-dotnet8`。本地客户端：`C:\CQYH\swvenClassis`。
本轮包：`D:\1.05\releases\Swven-OwnLauncher-20261211-v3`。
远程未操作，服务端未启停，没有修改玩家等级或物品，没有 Git 提交。

## 实际验收状态

- 原卡进场原因：真实角色60级、服务端配置封顶52级。`wMaxLevel` 来自配置，不能据此拒绝已有角色的 `byLevel`。已改成各自检查原生0..100/1..100边界，角色身份、签名、线程、选择epoch、地图校验保留。
- 用户已实际确认“不卡进场”。本轮原生日志：begin359ms、首次属性563ms、后续属性31ms，收到真实血蓝；这不是Logo总时长。
- Logo只补用户INI没有生效：实测原生Bink启动列表count=0，游戏启动重生成用户INI。最新PAK仅将DefaultEngine.ini中StartupMovies=logo取消注释，359条中其余358条内容SHA不变。
- 新PAK SHA `BE42137B1186FCCDD9F4EA2E908CCCBC38989BC227584A5F105233F245D1DA82`、长度26772233。MapCatalog和Provider精确身份守界已同步，未绕过校验。没有替换或解密磁盘logo.bik，避免双重解密。
- PAK与自有配置已部署；实际Logo播放及迁移Hook后的新一轮登录仍待用户确认，不能沿用旧会话宣称均通过。保留原生只读LogoProbe日志。

## 目录与可编辑配置

登录器必须在客户端根目录运行，只读EXE所在目录，不再使用历史路径或目录设置按钮。

```text
swvenClassis/
  JinlinLauncher.exe
  local-list.txt
  SwvenAdapter/
    Launcher.exe                 本服Runtime，不是第三方原登录器
    profile.ini
    components/CQYHHook.dll       必要兼容依赖，原字节保留
    SwvenLoginTrace.dll
    SwvenRoleDispatchTrace.dll
    original-network-public.json
    swven-server-table.zlib
  MMOGame/Config/00000.pak
  Binaries/Win64/...
  keys/swven_multi_tables.bin
```

`local-list.txt` 可改服名、区服入口和[链接信息]下的游戏官网、游戏充值、客服中心、资料站、客户端更新FAQ。链接默认注释，不含第三方网址；没有网址时入口禁用。当前默认仍是本地账号8011与本服10.0.144.46:18701，改入口必须与实际服务端配套。

`SwvenAdapter/profile.ini` 只含Game路径、两个原启动签名和3个环境占位符。不要随意修改启动签名；它不是第三方账号缓存，也不含原Launcher.service_url。

本服可选连接配置名为`swven-cpp.launcher.json`；其中ClientRoot不生效，客户端目录始终是EXE目录。登录框不再读取根launcher.ini中的第三方AuthSession。

无源码Hook不能作为普通配置任意编辑。本轮只隔离到组件目录并保留SHA，不声称已重写其全部内部行为或彻底去除第三方二进制依赖。

## 已归档的旧文件

根目录原`Launcher.exe`、`launcher.ini`、`CQYHHook.dll`、`launcher.json`已移出。备份与部署前文件在：
`D:\1.05\client-archives\swven-launcher-legacy-20261211`。
原INI可能含账号缓存，仅作本机私有恢复资料，不要发布或提交Git。

早前抓包和诊断资料仍在`D:\1.05\client-archives\swvenClassis-cleanup-20261211\docs\captures`；不要当作删除丢失。

## 后续编译发布

先发布`SwvenAdapter/Runtime/Launcher.csproj`到`SwvenAdapter/payload`，再运行`Publish-CppLocal.ps1`。
UI项目已递归携带组件目录，脚本追加`ClientPatch`。本轮PAK保存在`ClientPatch/MMOGame/Config/00000.pak`，需与匹配DLL一同发布；不可混搭旧包。
构建成功和静态配置检查不等于全玩法完成。完整场景通知、NPC和其他玩家外观及其他协议仍按主进度待办，不重跑已通过矩阵。

后续实际运行：swven-20261211-114142-e2d2e5a7/PID16720，自有profile已真实认证及角色列表正常归一化（2750ms），没有根第三方3文件；LogoProbe原生列表1项logo（此前0），配置已采用，实际动画和本轮迁移后进场画面仍待用户确认。不得把count1当实际播放已通过。

## Logo黑屏：限定视频的软件显示兼容路径

后续用户确认原生视频流程已出现但画面黑，Esc可继续。透明日志已确认实际BinkOpen收到BIKi且成功，注册YUV双帧缓冲/DoFrame/NextFrame推进正常；不能再替换磁盘视频为明文。离线CPU图已解出真实Logo；主EXE绘制代码仍按原完整.text SHA保护，没有为视频改代码页或绕过校验。

已启用本地兼容显示：SwvenAdapter/profile.ini 新增 [Video] SoftwareLogoFallback=true；设置false可关闭。只识别当前3601372B/1920×1080/92帧、完整解密SHA匹配的Logo。原codec、flags、视频内容、声音和Esc路径保留，在原DoFrame后复制已解码RGB到独立非激活工具覆盖窗；窗口保持比例、随游戏客户区、切出游戏隐藏，3秒或原BinkClose时关闭，不接管输入焦点。其他视频和游戏场景不走该显示路径。

实现位于Native/LogoCpuPresent.h；独立头编译及8项离线守界/比例检查通过，最终完整DLL与Runtime已编译并备份部署。真实画面仍待本轮用户确认，不把离线检查或像素采样当显示验收。兼容代码不硬编码本机客户端目录，从当前会话环境读取根目录。

证据与备份：compat-audit-20261210/swven-login/bink-black-screen-20261211；video与Shipping的SHA仍分别DC16A2.../084CEC...，没有资源替换或服务器操作。真实原生GPU黑屏的唯一内部根因尚未确认，本次交付是限定Logo的显示兼容修复。

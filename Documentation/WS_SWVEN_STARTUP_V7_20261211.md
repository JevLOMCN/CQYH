# 启动加载优化及提前显示list标题

v7保留v6的实际预加载优化：标准/HD配置25/23个非登录面板改为PreLoad=FALSE，功能条目及其路径不删。实际HD启动日志从61个预加载面板减少到38个。359个PAK条目只有DefaultUI.ini及DefaultUIHD.ini改变，其余357条不变。

## 本机采样

对比swven-20261211-130154-ea414b6f与swven-20261211-132626-14f36cd8，CG结束到采样窗口连续响应且累计读取稳定的时点约21.954→16.125秒；最长连续不响应约10.358→4.440秒；最大累计进程读取1826449609→1788532716字节。它不是开门首帧的精确引擎回调，也不是等冷缓存下的重复受控基准；仅作为同机两次实际观察，不能承诺每次加速固定秒数或全机型比例。

用户确认v6标题CG前仍显示旧字、CG后才变为本机-local1。v7将所选list标题通过环境传入游戏，在CreateWindowExW创建原生根窗口和SetWindowTextW更新标题时，仅替换原“元橙永恒”前缀的标题；排除子窗口、带父窗口者和系统对话框。其他应用不受影响，游戏主EXE及其.text不修改。周期同步仍作兜底。提前显示的实际画面待用户下一次启动确认。

list示例：本机|local1|本机一区|... → 窗口标题“本机 - local1”。源码：D:/login-dotnet8/Wushuang.Launcher/src/SwvenCppAdapter.cs、SwvenAdapter/Runtime/SessionRequest.cs、Program.cs及SwvenAdapter/Native/WindowCaption.h。以后修改list前两项，重新拉取列表并启动所选区服即可改变标题，不需要重新编译名称。

## 部署与边界

已替换C:/CQYH/swvenClassis/JinlinLauncher.exe，SHA256 B5B5D78FD70FCC34EBABFED4BE77B4A0F961C481BCF15EE908AA372DE1406A99。保留v6配置PAK 7CE5F6BD7BBF3C41A7A3A6FF2EAFF9EE86CEA8838C3319B4E8C4478482A4D9DB与用户HD预加载配置。v6 EXE备份在startup-optimize-20261211/JinlinLauncher.v6-before.exe；退回优化前需成套恢复client-archives/swven-startup-optimize-20261211-132546中的EXE、PAK和用户UIHD。

Native、helper及单EXE构建通过，标题定向边界测试通过（原厂标题、其他标题、对话框字符串/ATOM、子/父窗口、空/短标题、缺失list标题）。提前显示待GUI验收；被延后的面板首次打开与全玩法尚未全部验收，首次打开可能有按需加载开销。实际无响应尚未完全消除，继续优化需依据新日志，不能把转场层遮盖当作进一步提速。

客户文件仍只有一个EXE，资源密钥内置，不释放独立密钥文件。当前仍读本机HTTP列表，异地发布前换公网列表地址。无服务端启停，远程服务器未动，无Git提交。

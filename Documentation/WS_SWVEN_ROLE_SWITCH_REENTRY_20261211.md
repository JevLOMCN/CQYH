# 小退换角色卡进场修正

2026-12-11 22:45这一轮PID19288：原生保存完成1009已返回，真实1004角色列表紧随其后。原生仍处于Loading3清理旧场景，登录列表元数据却限定controller必须在login_fast，导致列表被拒绝；之后选择另一角色的真实Begin176又被旧角色身份检查拒绝。日志分别记录 `Role lifecycle rejected: module/metadata/thread boundary` 和 `current identity/hero/received-begin boundary`。这是不同于v20旧尾包原样转发的另一处问题，保留此前帧隔离修复。

修正仅发生在签名验证后的真实小退链：1009后紧随的合法1004允许对当前真实场景controller做完整类、反射布局、实例与线程校验，调用既有原生ResetData，再正常回选角。正常初登和创建仍限定login_fast。换角色时额外记录已退角色、选择epoch和controller/Pawn，仅在该轮真实列表已成功提交、新选择epoch递增、controller对应且角色身份为旧角色或当前选中角色时允许正常Begin重新绑定。未知角色、旧epoch、未提交列表、异controller/旧Pawn不匹配仍拒绝。无直接清角色物品或强制InGame。

196项身份边界检查和实际生产Native DLL编译、单EXE打包通过；未替用户做游戏验收。只读活进程字段采集因权限拒绝，未取得live-before字段，不将其当证据；判断依据为本轮已保留的实际原生日志及现有源/原生ResetData代码。

22:52:51仅替换本地 `C:\CQYH\swvenClassis\JinlinLauncher.exe`，SHA256 `D612600A034134C9320C8C353107E43702E60932CBAC7D041A255E8237B8B75F`。备份 `D:\1.05\client-archives\swven-role-switch-20261211-225244`。审计和部署清单在 `D:\1.05\compat-audit-20261211\role-switch-reentry`。GS/Gate沿用v25，未重启服务、未更改PAK/游戏资源/玩家数据/远程服务器；待用户复现验收。

原七项功能的并行任务仍在独立实现，未混入这份紧急客户端包，不把本补丁说成七项功能已部署。

## v27：撤回过早Selecting请求，修正黑屏回归

用户确认v26返回选角黑屏。实际PID12136日志表明1004已完整成功提交，但返回还在Loading3时主动调用Selecting2。此调用会与原生ReturnLogin异步返回场景交错。v27仅首次Login1请求Selecting，真实保存返回不提前切状态，由原生完成。23:01:10本地替换EXE SHA256 5C61CFD3B49499F852140C6274BBB8772BD492FF840522EA9D197810EBC6017A，备份client-archives/swven-role-switch-20261211-230103。D掉载中断的首次publish-v27没有进入try修改UI源码，没有覆盖客户端；恢复后验证PE和源码并重新打包，采用旧helperpayload，不混未部署排行/商务。server_restarted=false、gui_verified=false，等待用户。不能以196纯策略检查冒称异步GUI通过。

## D盘掉载后的本地服务恢复（23:21:34 READY）

v27包9个内置文件与清单逐个SHA、ZIP CRC均通过，客户端PAK与源DF4E…一致。23:02启动EOF并非ZIP坏：MySQL已退出，账号认证连接结束。补MySQL/Guard后，掉盘前GS/Gate/MS/DB又在23:08传送后退出；旧进程日志句柄停止落盘，不能将这次后台EOF归为客户端法阵布局错误。

正常stop在120秒后明确只剩精确归属本地的无状态Balance/Login；确认角色服务已无GS/DB/MS/Gate后，只清理这两个残留、Guard正常quit，数据库/共享Cert/Name不动。新GS19532/MS4812启动时旧Cert已退出、8111无人监听，源码_InitMathTable只连一次后空转且不重连；仅补Cert无法救回两等待实例。恢复Cert26604、校验其监听后，确认两进程尚未完成初始化/无角色服务，结束这两精确等待实例，再用正常start启动MS13480/GS2292。23:21:34 GS真实all servers are ready，外层start确认READY，Gate24808/DB25744为同轮新实例。

本地control.py与控制台Templates/control.py已同步ensure_cert_ready：确认本区Cert映像/创建身份仍有效且8111监听归属该PID，才启动GS/MS；超时直接解释缺Cert，不让两个初始化器永久空转。证书此前只校验进程启动、没有就绪等待，属真实启动竞态。已备份原控制脚本在role-switch-reentry；未部署七功能候选，远程不动。GUI小退/换角色/传送仍由用户验收。

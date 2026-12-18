# 寄售物品真实列表显示：管理器地址修正（v34）

> v34真实物品显示已由用户截图确认；时间/价格仍异常，v35已改用挂牌模型修正，详见WS_SWVEN_CONSIGN_LISTING_FIELDS_20261212.md。v35 GUI待用户。


2026-12-12 01:16:51已只替换本地`C:\CQYH\swvenClassis\JinlinLauncher.exe`。服务端没有重启、文件未改，GS1620/Gate5672/MS17852/DB18796仍为原PID。实际已上架的订单和物品未修改，远程服务器未动，游戏UI由用户验收。

## 本轮实际链路

用户截图仍是五行样例文本。01:07:16到01:09:57的真实620请求均由MS返回kind2；上架后count从0变1，再变2，Managed已使用真实角色/epoch签名OWNCONS1。当前Native日志不再拒绝代码签名，却始终`selling page is not current`。这表明真实列表已到客户端，未进入UI渲染；截图中的abcdef单价不能当成真实订单字段错位。

## 直接原因与修正

v33使用的静态管理器地址30C8110比原生getter返回值多4字节。因此页状态读错，后续列表指针与临时状态写入也会偏移。本次不只更改一项页签判定：

- B40582的原始LEA字节`488d1d837b5802`，指令尾B40589加有符号位移得到30C810C。
- B405A3的原始LEA字节`488d05627b5802`，指令尾B405AA得到同一30C810C。
- 初始化标志的load/store两条RIP指令均得到30C8578。
- 真正state=30C811C，真实链表=30C81F4。

新增ResolveManagerLayout只读取确切机器指令并解析位移，要求两条返回分支一致、标志读写一致，再检查范围。所有页状态读取、临时状态更新和列表事件共用该derived manager，已不使用旧30C8110。保留代码/vtable、模块哈希、线程/真实角色epoch、当前页、可写内存、真实Item19等守界。

此前错误在读页状态时即被保护条件拒绝，未调用原生解析/列表更新；本次修正后仍使用实际675解析和原GFx渲染，不生成假订单、假物品或成功回执。原订单重新查询即可，不需要再次上架来验证列表。

## 检查与交付

同SHA捕获text/rdata的机器指令回归通过；刻意把一条LEA位移移4字节会拒绝。115项Native消息边界检查及完整入口编译通过，实际Native DLL和单EXE已构建。没有成功读取live内存，未构造manager运行状态，也没有代替用户执行GUI或真实交易测试。

本次只替换客户端EXE；helper、礼包PAK B0663CAA…、上架/购买后台保持。原角色小退/聊天/五档礼包等修复一起保留。

登录器SHA256：`789AF23D4A62F5AAB6FE9C2431232414F442A58736722091AD98D4CCA154F6B9`。

Native DLL SHA256：`5053ADE00BA7A6A4671FEBD0F2972CE64919F8C3774C70B76B2275BF7A404BEF`。

备份：`D:\1.05\compat-audit-20261212\consign-manager-base\backup-20261212-011627`。发布候选：`D:\1.05\releases\Swven-SingleLauncher-20261212-v34-consign-display\JinlinLauncher.exe`。最新29个安装文件SHA已复核，引用见`D:\1.05\compat-audit-20261212\consign-manager-base\CURRENT_RUNTIME_HANDOFF.json`。旧v33显示仍不通过的事实保留，不能把先前静态检查写成GUI通过。

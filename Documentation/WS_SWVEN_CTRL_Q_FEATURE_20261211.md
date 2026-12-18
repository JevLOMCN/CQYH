# v24 Ctrl+Q：真实进场自动战斗功能标志遗漏（2026-12-11）

## 最终证据与修正

用户最新复现swven-20261211-220557-f4926c25，活客户端26868。本轮日志无267/271；有未支持352。只读PROCESS_QUERY_INFORMATION/PROCESS_VM_READ读取元数据与有限功能状态，未写当前游戏进程。

原生MMOKeyManager输入路径10BFF00->10BF620在10BF87F明确硬编码Ctrl+Q：Ctrl按下且VK_Q，要求GlobalData@3089C00+748非0，才调用11AECB0切换GamePlayDataManager状态并更新GameAssist面板。活进程该值实际为0（其相邻模式位亦为0）。绑定表里没有Ctrl+Q是正常的，不能据此添加额外绑定。普通Q另有功能，所有自定义绑定保持。

服务端EncodeGameDataBegin已在176字节包139写2；参考服务器封包.cs明确该字段是“开启自动战斗”。现有CanonicalBegin校验了该常量，却没有调用原生设置函数，导致原生Ctrl+Q前置条件一直不成立。原生10EC1A0函数对模式1/2/4设置GlobalData+748/+74C/+750。本轮只在真实签名Begin、实际选择身份/epoch、模块完整性、地图、元数据、线程校验全部成功Applied之后，将实际body[139]传给该原生设置函数。额外校验精确函数24字节签名及可写数据区；无代码页修改、无猜测字段、无强制战斗开关。

新日志：Canonical auto-battle feature from actual Begin139=2: available=0->1; native setter, server entitlement still required。用于用户下次进场核对标志是否真实落地；本轮尚未运行GUI，不能把该预期日志写成已经出现。

## 已撤回的调查假设

352仅凭时间相关不足以认定为Ctrl+Q授权包；其发送点CCE710的调用链还有其他用途，没有实施352转发或私有授权请求。默认键表缺Ctrl+Q也不是缺绑定，原生另有硬编码分支。本轮不改这两处，不改任何普通键。v22的373结果码与v23的特权编号兼容修正有独立依据并保留，但均不能单独解释本次原生前置功能标志为0。

## 构建与部署

增加OwnedAssistFeature.h，与OwnedSceneBridge的Applied Begin衔接。320项只覆盖调用边界策略（opcode/长度/模式/线程），不是实际按键或真实WS验收；Native DLL及单EXE构建成功。保留F12基础用药、至尊/礼包、PAK以及小退修正。

用户已退出后确认无残留，22:22仅备份替换本地JinlinLauncher.exe：6E765CE4B0EED6FBFE5FA49B7A107DFFFCB7D27431EFE3183D21A2F6BA496235，备份client-archives/swven-auto-feature-20261211-222209。PAK仍DF4EBD15…，本轮未替换PAK或启停服务；GS12700/Gate12964沿用。远程未动，未直接改玩家数据或物品，未提交Git。Ctrl+Q开启/关闭最终由用户重新进场验收，gui_verified=false。

证据：battle-auth/native-functions.json（只读快照）、ctrl-q-native-branch.asm.txt、feature-native-setter.asm.txt、verify-evidence.py、checks.log、native-build.log、publish.log、deployment.json。只读工具未使用REA服务，不冒称REA分析输出。
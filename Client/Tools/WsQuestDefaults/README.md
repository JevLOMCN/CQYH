# 七职业任务默认模板修复

苏醒(三)的装备事件按 `UQuest.CheckClassVar` 数组长度读取职业条件。当前无双脚本包的 Default__Quest 只有六项；任务由 StaticConstructObject 创建，不从七项齐全的 Qt_Mir_Pb03 子对象创建。因此仅补 quest.txt 第七列无效。

本工具从传入的当前 MMOGame.u 解密、解压，复制空白默认项追加为第七项，仅重定位 Default__Quest 出口。验证其余 34,399 个出口的偏移、长度、字节，以及目标其他属性完全不变，再加密并验证往返。拒绝非六项、非相同空白项的输入，不自动部署。

构建：`dotnet build -c Release`；运行：`dotnet bin/Release/net9.0-windows/QuestCdoPatch.dll <当前MMOGame.u路径> <独立输出目录>`。依赖现有 Mir3DEditor UELib/LZO 及无双登录器的客户端解码表，路径在 csproj 与 Program.cs 中。

源码 Quest.uc 同步保留 CheckClassVar(0)..(6)，避免后续源码编译丢失枪手、妖师。

2026-11-28 实机验证：妖师穿戴99900199后 classVarNum=7，expected=99900199，任务变量1从00008000变00408000，通过真实137上传；用户已正常提交苏醒(三)。证据在 D:/1.05/compat-audit-20261127/quest1443-cdo-fix/。

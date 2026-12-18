# 无双七职业创角技能图标：最小资源补丁

此工具仅针对本轮冻结的无双 `UI_Login.upk`。不替换整套 UI、不混用 1.05 回移包、不修改客户端 EXE 或网络协议，也不把密钥和 UPK 写入仓库。

## 首版缺陷与修正状态

首版 SHA256 `ffc0d84bdeb6bac49e11d4ec51d5ac5008ae014d778f6577da2db0e9e5afc646` 已拒绝，**不得部署**。首次有界模拟器漏查了真实 AVM2 verifier 的回边要求：发射器只记录标签偏移，没有生成 `OP_label`。Adobe [Verifier.cpp](https://raw.githubusercontent.com/adobe/avmplus/master/core/Verifier.cpp) 的 `checkTarget`（3131–3135附近）要求回跳落到真实标签或已知前向目标；首版的三个循环入口不满足。只验证运行路径和栈上限不足以证明 ABC 合法，先前“技术就绪”结论不充分。

主任务的实际 A/B 已发现恢复原资源后能够进入角色页，旧资源与启动卡死有明确关联；尚未取得 Flash/Scaleform 错误码来直接证明具体挂起内部路径。修订 2 为所有生成标签发射 `0x09`，新增独立的保守 CFG 检查并确认旧 ABC 会被拒绝。修订 2 的实际 Shipping 验收仍需主任务完成。

## 已取得的结构证据

- 原加密 UPK SHA256：`fc4fb74655db0760b2935a22d6f91adab7b0dfc717fdec588caf283463d8071f`，大小 3,268,882 字节。
- 使用外部 WS 位置表解密后，GFX 位于 UPK offset 328,730，长度 224,820，是未压缩 GFX。
- 该 GFX 的 AS3 ABC 有 2,398 个方法、2,347 个方法体、260 个类。
- `CreateModule.UCSetAllSkillShow`（方法 1670）原来仅 8 字节，把输入数组写入 `cacheSkillShowArr`。
- `CreateModule.CreateGrpChange`（1657）只有在缓存非 null 且职业索引合法时，才调用 `CreateModule_Description.SetSkillShow`（811）。后者读取四槽对象的 `slotType`、`iconName`、`skillID`，交给 `MyItemSlot.SetData`。
- `CreateModule` 构造方法 1671 原来仅调用 `super()`，没有默认技能数据。

这证明缺少有效缓存会让技能槽没有数据；**本次静态分析没有证明 Shipping native 代码实际是否调用过 setter**。资源补丁为缺失/不完整的初始化提供 fallback。PNG 存在也不等于 Unreal 图标加载管线必然成功，最终仍须 Shipping 实际验收。

## 修改范围

1. 构造方法初始化七职业、每职业四个技能对象。数据从现有 `MMOUICreateRolePanel.cpp` 的 `s_SkillIds` 与 `s_SkillIcons` 提取；`slotType=6` 对应 `ESPType_SkillPanel`。
2. setter 改为逐职业合并有效的完整四槽行。null、空数组、null 行、短行、缺少字段/空图标的行保留默认值。只有 `iconName` 非空、`skillID` 存在且可转换成正整数、`slotType` 非 null/undefined 的四槽行才覆盖该职业。不强制外部 slotType 为 6，不妨碍有效官方数据；六职业数组也不会清空第七职业。
3. ABC 增长 961 字节。将非功能 Metadata XML 从 1,161 字节缩为有效的 `<x/>` 加空白与 NUL，总长 200 字节，抵消增长。保持 GFX 未压缩、同长度、同签名，不使用 CFX 或改变包导出偏移。

验证：UPK 大小不变，GFX 外全部字节相同；426 个非 Metadata、非 ABC 的 SWF tag 按顺序逐块字节相同；除两个目标方法外所有方法体代码相同；类与方法数量不变。

## 生成候选

```powershell
python Client/Tools/WsCreateRoleUi/patch_login_skills.py `
  --input '<冻结的原版 UI_Login.upk>' `
  --keys 'D:\客户端加解密\keys\ws_pos_tables.bin' `
  --output-dir 'D:\1.05\ws-client-ui\login-skills\reproduced'

python Client/Tools/WsCreateRoleUi/validate_login_skills.py `
  'D:\1.05\ws-client-ui\login-skills\reproduced'
```

输入哈希或解密后哈希不同立即拒绝，防止对未知版本、已修补文件重复修改。可用 `--source-cpp` 明确指定同契约的技能数据来源。不会部署输出到当前客户端，不需要停止游戏即可生成工作区候选。

产物：

- `UI_Login.skills-fallback.encrypted.upk`：候选客户端资源。
- `UI_Login.skills-fallback.plain.upk`：供结构检查。
- `LoginWidget.skills-fallback.gfx/.swf/.abc`：提取、修补后的内部对象。
- `resource-patch-report.json` 与 `resource-patch-validation.json`：哈希、范围和验证记录。

本轮默认源码生成的候选加密 SHA256：
`38560bc97c6b95cdb28b46eada45ce845318a19736c1355c3bce973f59a84991`。

## 验证边界

验证器先做独立的 CFG 检查，再运行仅执行这两个生成方法的有界 AVM2 小模拟器；两者均不是完整 Flash/Scaleform 实现。CFG 检查按 Adobe 官方约束核对指令边界、真实回边标签、所有路径的栈高度/类型合并、scope 范围、寄存器与常量池边界、super 构造顺序、对象键类型及无越界 fallthrough。它检查 28 个默认对象、空与有效输入、六/七职业覆盖、分支终止和栈上限（构造实测 8≤声明 9，setter 3≤4）。另有完整 ABC 重新解析、SWF tag 比较和加解密往返检查。

这些检查不替代真实 Shipping VM 的 verifier、图片加载、鼠标悬浮或切换职业测试。JSON 中 `runtime_verified`/`shipping_runtime_verified` 保持 false，直到主任务实际运行验收。若图片仍不显示，应继续检查 native/插件的图片解析管线，不能据此宣称所有资源都缺失或改用整套新包。


CFG 回归测试：

```powershell
python -m unittest discover -s Client/Tools/WsCreateRoleUi -v
```

四项测试包括旧式无 OP_label 回边拒绝、正确标签循环接受、分支栈不一致拒绝和局部寄存器越界拒绝。当前 CFG 检查覆盖的是生成指令子集；不等于运行了 Adobe 或 Scaleform 的全部 verifier。

## 无双后12个快捷格显示候选

`patch_extra_slots.py` 仅适用于 SHA256 为
`71911be51e7c90851e3a47e99a207d7149781bc461ac416c1dc715dac8bc087e`
的 `UI_SkillbarWidget.upk`。它把 `ActionBar.UCShowExtraSlot` 中五条
`getlocal2` 改成同长的 `pushtrue`，包括缓存比较与三个显示对象的 visible
写入。slotIdx、控制流、其它方法、元数据、UPK/GFX/ABC 长度均保持不变。
这是空快捷格的视觉显示修复，不增加 GS 装备技能容量，不授予技能。

```powershell
python Client/Tools/WsCreateRoleUi/patch_extra_slots.py `
  --input '<独立原始 UI_SkillbarWidget.upk>' `
  --keys '<工作区外 ws_pos_tables.bin>' `
  --output-dir '<独立候选输出目录>'
```

工具只输出候选，校验加解密往返、完整包恰好五字节变化、所有其它方法与
所有分支地址不变，并运行72种槽位/原生显示参数/缓存状态的独立小范围模拟。
它不替代真实 Scaleform 启动测试。若缓存已经为 true 而显示对象被其它逻辑
单独隐藏，保留的原方法提前返回不会修复该不一致，需要另行调查。

此前一次只读分析曾误将交错 FName 初始化中的前一个全局变量当成此事件，
据此提出的 native ABI 不匹配结论已撤回：`0x1432B0CB8` 实为经验容器事件；
真正 `0x1432B0CC0` 的快捷格事件原生与脚本均为正确的双参数。此候选不修改
原生事件 ABI，也不使用该错误假设。

实测第一版五字节候选仍显示12格：若原生没有调用显示事件，`configUI`
会在首次初始化隐藏后12格。增加 `--show-initial-empty` 可制作八字节候选，
另外只将 `ActionBar.configUI` 的 `index>11` 分支中三个 visible 初值改为
true；仍为等长一字节布尔指令替换。工具完整解码542字节初始化方法，核对
全部分支地址与24格初始化模拟，确认前12格未变化、后12格三个对象显示。
此选项仍需真实客户端验收，不改变技能容量或技能所有权。

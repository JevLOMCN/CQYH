# 新版金家铁匠重铸审计（2026-12-11）

本目录是提供给统一构建者的独立修正候选，未直接修改公共 item_bag.cpp、运行配置或玩家物品。GUI 及游戏内结果交用户验收。

## 已确认的普通装备链路

- NPC 6126 金家铁匠，服务端脚本 6126_ChongZhu，25 级入口限制保留；`strWorldForge` 使用 `<#UI:EquipRemake>`。新版 StringMap、NPC EnableDiag_Gamble 与 native bInteractGamble 均有对应定义。
- 新客户端发送 opcode 200、长度 10：DWORD 类型位于 +2，DWORD 等级位于 +6。真实 Shipping sender RVA CD6AC0；12 月 8 日现有抓包中十条请求均为 type=8（项链）、level=0。
- 统一适配者已增加 200/10 → 旧 198/10；旧 Gate 对装备 type 0..10、level 0..2 校验，并交 native c2g_gamble_advance。结果旧 293/14 → 新 296/14，真实新版结果处理器 RVA CD6CF0。未发现普通重铸必须补发的独立权限或查询请求。
- 普通六种配方与客户端消耗一致：武器和衣服 111001×90、头盔和手镯×75、项链和戒指×60。既有成功率为 500000/1000000。总计 76 个原生装备产出全部存在于新客户端配置；通用 RequireClass 明确包含全部七职业。没有添加假掉落、占位装备或改动既有成功率。

## 缺配置时的无响应原因及补丁

`CItemBag::GambleAdvance` 调用 `CanInteract` 后 nResult 成为 errSuccess；后续缺少掉落组时，原 `LOG_PROCESS_ERROR(drop_group_data)` 跳到 Exit0，仍返回该成功值。上层因而不会发出失败结果或错误通知，界面表现为点击无反应。

`gamble-invalid-recipe.patch` 仅替换此函数中缺配方、缺掉落组的两处检查，明确返回 errItemCannotUse。上层现有 OnGambleAdvance 在非成功时发送 DoGamble(0,0) 并通知失败。检查发生在 DeleteItemId 之前，因此不会为无效配置扣料。合法普通配方算法及 RNG 均不变。

## 必须保留的实际边界

- 新版 EEGambleLevel 为 0 Ordinary、1 Advanced、2 Replace、3 NewComer。2 是符文替换用途，不应凭旧 Gate 的 `<=2` 条件发明第三档装备配方。
- 新版 type 11 是技能书，不属于当前 native 装备枚举 0..10。新 opcode 198/2 是旧 196/2 的技能书重铸请求，**不是普通装备初始化查询**。这两项应使用技能书业务独立接入，不能混入装备 GambleAdvance。
- 当前 native 缺少武器、衣服的高级配方；其余五种高级配方所引用的 1100020/30/40/80/70 掉落组也不存在。此次补丁使其可靠拒绝，未宣称高级产出已开放。
- 未部署的全量迁移候选中虽然有类似高级组，但包含 111001 碎片等非装备产出。直接复制会违反 native 生成后“必须是对应部位装备”的断言，而且发生在扣料之后，不能作为安全高级配方。
- 新版 299/300 是重铸累计进度同步；native CGamble 世界/个人累计逻辑目前停用，不是已证实阻止普通请求的查询。没有为了显示进度而造计数。

原始静态证据及配方明细在 `D:\1.05\compat-audit-20261211\new-features\reforge`。审计未读取玩家物品、未连服、未重启或部署。

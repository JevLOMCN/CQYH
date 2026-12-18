# 妖师与召唤物受击反馈候选（2026-12-13）

分支 `codex/ws-sync-105`，保留原有修改。本子任务未自行部署、停服、改玩家账号或操作远程；服务端对象与客户端候选交统一发布任务。`gui_verified=false`。实际安装状态以 `WS_CURRENT_PROGRESS.md` 最新发布段落为准。

## 普通命中后仰的共同断点与实装

实际 Shipping 的命中处理器 `0xAD04D0` 按攻击者武器类型查询该技能的 `ClientCommonAttribute.HitGroupInfo`。没有匹配项时命中类型保持0，随后正常伤害只剩元素特效。普通数字和血量正确，不能证明这个模型反馈分支正常。

从当前客户端 PAK 只读解密并按原生 UPK 属性格式审计发现：妖师正常武器13在32010、32170等攻击模板的命中组缺失，只有0/1；3200本身明确将13映射为无命中类型0；战魂32033/32034/32035/32037的命中组为空，NPC攻击者原生武器类型0同样取不到反应。分身复制的武器外观走同一13分支。这是本体、攻击法术、战魂和分身共用的正常反馈断点。

当前 `00040.pak` 的 `GamePlayData.DamageProcessData` 已有完整正常受击：Result6+HitType1～6/8等调用既有 `Wound1/Wound2`，暴击Result7调用 `Woundcritical1/Woundcritical2`。组件是 `EAL_LowWound`、`bForcePlay=false`，并非服务器硬直。

资源候选只修改 `00041.pak` 中13个妖师技能成员、56个确有攻击类型的模板之 `HitGroupInfo`，补82项武器映射。原有有效的0/1/13组保持；缺13时复制该技能原0/1组；战魂缺失0组按原生魔法/物理分别接已有元素6/肉搏5类型；3200的13类型0按同模板0组补为肉搏5。全部82攻击模板及铭文/子技能均审计，原本已完整的模板不改，四类辅助技能资源未动。`GamePlayData`、其他职业、原有技能动作/粒子/弹道/命中点完全保持。

候选位于 `D:/1.05/compat-audit-20261213/v59-sorcerer-hit/candidate/00041.sorcerer-hit.pak`，SHA256 `1E2966EAE14E0ED1111FA93D4C0D81E94A2F99FA7106D31F516EC32CEE1F9F86`。基线现有PAK SHA256 `DB6495E56C993B975587BF10FD13F2165230D8534C7C73AECFFF53B065582E75`。`HITGROUP_CANDIDATE_MANIFEST.json` 提供每个 archive/member、原密文SHA、新密文SHA、独立候选路径和明文SHA，供登录器嵌入成员与直接本地安装使用。

## 两项配套协议修正

1. GS 的 `sfbCrit=bit0` 经 Gate 转成旧 WS 的 `0x400`，旧适配器又原样送入新版。实际 Shipping 的 `0xAD038A` 结果分发表将 bit0 解释为 Result7（暴击），bit5 为 Result6（普通命中），没有 bit10 分支。原暴击会落为 Result0，目标的 `PlayBloodEffect` 只接受6或7，因而缺反馈。新增 `SwvenCombatCodec` 在三种结果包统一恢复语义：旧95/96施法目标表和97最终命中中的 `0x400` 转为新版 bit0，其余字段保持。所有技能、本人、战魂和分身共用，不按技能编号硬编码。
2. 原生 `CCharacter::Stiff` 的真实 freeze/release 经 `DoCharFreeze` 发 native52，Gate 与托管均漏接。现在保持13字节目标ID、0/1开关、XYZ，经旧WS52送新版53。新版处理器 `0xCD0130` 确认读取相同偏移并调用目标 `SetFreeze`。这仅恢复服务端已经产生的控制通知，不为普通伤害制造冻结。

未改变伤害公式、CD、施法/受击硬直、战魂单体和攻击间隔、分身选敌及伤害次数；未添加攻击或全局反应组件。

## 验证与画面边界

普通 `0x20` 已是新版 Result6。本轮重放 v42 三条真实3200/3201/3217业务中的所有施法/命中原包，除opcode外逐字节保持。当前新版98处理器不读取旧包的硬直毫秒，不能用增加该字段来补动作。`MMOActor.uc` 声明及实际 `0x126E460` 均确认 Result6/7 后续调用是 `PlayBloodEffect`，其普通血效仍走目标资源原有概率。

从完整候选PAK重新解密、原生读回，再独立解析全部命中组，82个攻击模板 × 武器0/13 × 普通/暴击共328条分支均能到达上述既有Wound组件；56个修改模板的其他属性和499个已审计对象保持，774个包内export的对象身份、索引和实际数据精确验证，1015个非目标PAK成员密文逐字节保持。证据为 `HITGROUP_SEMANTIC_CHECKS.json` 与候选清单。

协议和生产资源路径已实装、检查通过，游戏内实际模型动画仍由用户验收。原有低优先级Wound不会强行打断目标高优先级动作；未通过GUI观察时不把资源路径检查写成画面已通过。

## 检查与对象

- 托管生产 helper 的2356项检查：v42真实普通包、512种原生flag组合往返、本人/战魂/分身18攻击ID与不同结果、0/1/3/255目标、每条目标延迟、目标/伤害/serial/硬直字段保留、真实freeze和release及非法边界。
- 新编译的完整 `test_ws_combat_protocol` 通过，新增真实52开关/ID/尺寸边界。
- `ws_combat_protocol.cpp` 使用当前生产 Release 的CL命令、同工具集14.43、隔离Fo/Fd、Y-成功编译。
- Gate待并入最新累计链接的对象：`D:/1.05/compat-audit-20261213/v59-sorcerer-hit/gateserver-ws_combat_protocol.obj`，SHA256 `F485F970F204A4691210C7B74E05FB080F325257BED2592C555F0568DB8CC028`。
- 托管源码位于 `v55-guide-guild/launcher-source/SwvenAdapter/Runtime/SwvenCombatCodec.cs`，入口只加 `SwvenGameplayCodec.TryDown` 一行。repo镜像为 `Server/Tools/SwvenClientSync/IntegratedRuntime/` 同名文件。
- 检查程序、原生函数片段及输入SHA记录：`D:/1.05/compat-audit-20261213/v59-sorcerer-hit`。

静态分析使用此前本机只读解密段快照，未修改 Shipping EXE；REA doctor实际报告Windows native authority不可用，本次片段来自已有capstone工具，不冒称REA反编译结果或GUI执行证据。

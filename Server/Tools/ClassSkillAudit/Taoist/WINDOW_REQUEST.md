# 道士窗口请求（首批就绪，不是交接授权）

## 2026-11-30 20:11 后续三项独立实现就绪，请排队交回

20:17最新冻结：范围效果补原生准备+施法反馈，最终模块副本19df5072ef854569baefefeb844cf5fb36aa8a0588bde4c2c29be7258600bb7a，语法/补丁检查通过；当前候选改用serial-remaining-independent-20261130-v4，对法师18678只追加到18679/5493引用，无错误告警。REMAINING_INTEGRATION_FREEZE.json指向v4。下面v3与旧SHA为前一阶段记录，不用于部署。仍等待明确交回，不自行启动WS或共享构建。

用户要求继续通灵、统御与3108，先独立实现/候选，公共窗口交回后再部署WS；并明确无另套配置时3108可先最小值。当前窗口仍归法师，本道士没有共享构建、部署、停启服或活动WS。

REMAINING_INTEGRATION_FREEZE.json为本轮唯一新冻结清单；公共taoist_skills.cpp/.h保持19:54交接版本不变，待交回再集成PUBLIC_REMAINING_INTEGRATION.patch。新副本domain-runes-version/taoist_skills.cpp只沿已集成的三伤害钩子追加功能，无Gate/CMake/ABI新接入。源码/Zs与实际生产规则独立可执行测试已通过；Python探针语法通过。

serial-remaining-independent-20261130-v3/setting按当前法师18676节点追加1节点到18677，5491引用无错无警；完整保留3888技能行/7469变量行/2362成长行/275铭文行。仅新增3108根1行/变量4行/实际客户端成长4行、实际WS30221/30222铭文2行、私有参数sidecar与MDF单节点。不得直接把此旧基线整表覆盖，交回后运行build_remaining_candidate.py对最新runtime再生成并校验。

通灵：注册、同图、活核心宠物；同主人毒的普通野怪实际命中增伤，参考平值3/5/7/10及20%，自然3*3范围再伤，子效果防递归，一攻击只掷一次。概率300*宠物等级复用原生235为明确重建，非官方值；严格3*3不按体型扩张；不嵌套CastInstantSpell改主攻击CD。统御（客户端名通天印）：双核心家族同存，仅实际30052/3010按原生X1增加4/6/8/10，遗忘/铭文变化/死亡或换图立即重新检查。3108按用户最小值1/2/3/4，45级实际成长表与现有level_sync保存/加载；仅神兽基础6048/49/55/56，排除骷髅/月灵/范围/殉爆，无概率或容量改动。

probe_remaining.py已准备tongling/tongtian/3108三模式，--window-confirmed与--server-log显式参数。正常书/装备脱穿/施法、自然宠物攻击/概率、真实97伤害与只读限量日志配对，覆盖双宠正负、未中毒对照、自然3*3双靶、44→45学习、遗忘停止、正常重登保存。尚未执行，不算WS验收。GUI=false。

当前阶段：首批公共接入与构建请求已就绪。在线窗口仍需协调记录明确交接；未获得前不自行构建或探针。

最新首批core为18560/5324（覆盖下文早期18559数字）：3019新增前置容量检查phase2，原生1294失败反馈且不收费。当前模块及首批接口可冻结集成；源码身份将记录READY_FOR_INTEGRATION.json，冻结后本任务只继续独立工具/数据审计，等待协调明确下一步。

首批：3019原生宠物召唤、3028/30280初级火符、3020/3021觉醒真实伤害。后续道盾、月灵、被动和强化将分批补齐。`prepare_integration.py`生成`PUBLIC_INTEGRATION.patch`（仅CMake与Char268入口），独立taoist模块MSVC14.43 /Zs成功；未写共享PCH/对象/tlog/库。

`stage_core.py --setting <最新表目录> --output <独立候选目录>`可重新生成；当前`candidate-core`原生引用验证通过，nodes18559/references5323，仅遗留法师2555原有两项warning。输入SHA见`candidate-core/manifest.json`：spell600f23dc…、spell_var732aea7e…、MDF5bbb69f0…。不是可跨基线直接覆盖的最终包。

建议集成：应用补丁、按最新基线串行生成道士首批、验证；统一窗口构建gameworld及独立GS后正常部署。首批在线预计20–30分钟：两觉醒双靶实际单次伤害/冷却/连接；初级火符MP及材料/目标/真实30280弹道；3019实际9291实体/上限/AI伤害/跟随/换图与保存重登。其余根未验收。

公共接入若需要只提供PUBLIC_INTEGRATION.patch；待明确协调交接后才构建/联机。候选必须按最新运行表重新生成并保留其他职业节点。真实WS测试使用自建class4账号角色，材料/法力/目标/伤害/实体/跟随/换图/保存逐项断言，不使用角色192。

后续独立候选已准备：moon、shield、strengthen、basic-variants，精确manifest/静态校验与边界见PROGRESS/TAOIST。PUBLIC_MOON_INTEGRATION.patch、PUBLIC_SHIELD_INTEGRATION.patch、PUBLIC_STRENGTHEN_INTEGRATION.patch为补充审阅件，公共头和伤害钩子只能合一次；它们不是全部已联机可验收的最终包。首批core仍只接3019，专用源码其余接口没有公共调用时不会生效。

护盾/普通月灵伤害修正必须放在ScaleRapid之后才消耗独立池；月魔伤害后效果共用AfterDamage钩子（在strengthen补充patch中）。请串行按最新运行表分别重生成并审阅，不可直接将旧MDF覆盖到别的职业候选上。

PUBLIC_SWITCH_INTEGRATION.patch已准备且公共源副本/Zs通过：仅class4的3025/3015r2把WS33转正常Role::CastSpell，背包扣符和MP/CC/CD与34同路。仍需真实33/34对照，不提前算验收；首批core不依赖此补丁。护盾、Moon NPC、施法、伤害前后公共副本五项隔离检查均通过。详各isolated-*/result.json。

15:55协调记录已读取，窗口当前归技能协调聊天并优先处理用户追加2041箭矢请求；道士未获在线交接，继续不构建/不联机。probe_pet.py已备好首批3019实体/AI/跟随/上限失败资源不扣/保存重登验收，使用--window-confirmed显式入口，尚未执行。

首批模块现保持READY_FOR_INTEGRATION.json中的SHA不再编辑，可由协调按窗口集成；公共源码仍只patch。2041基线更新后的四个后续候选已重新生成并通过验证，五包不相干行/旧18553节点字节保留检查通过。后续候选有明确未完成功能，不可当整职业验收。

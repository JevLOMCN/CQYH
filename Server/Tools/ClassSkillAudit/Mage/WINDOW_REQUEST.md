# 法师窗口请求

**本轮三铭文WS短窗已正常结束并明确回交主聊天**：同DE14版三案live-rune1-4/live-rune2-3/live-rune3-2真实通过，无活动WS。汇总THREE_RUNE_WS_VERIFICATION.json与THREE_RUNE_WS_ACCEPTANCE.md。此聊天不再自行联机/构建/部署，后续窗口以协调新记录为准；下方请求/阻断为本轮历史，原冻结输入仍保留。

**本轮真实施法验收预检新增阻断**：请协调主聊天集成时读取 `RUNE_LIVE_PRECHECK_BLOCK.json`。旧冻结runes-version要求绑定被动栏，实际WS2558学会即生效且无该被动栏请求入口，会全部不触发。另备 `live-amendment/mage_skills.cpp/.h` 最小修正，公共接入补丁沿用runes-version。旧冻结输入未改；新的单独副本及SHA供主聊天审阅合入，禁止按旧包无触发误判三个铭文效果失败。用户要求完成真实灼烧/减速/到期回滚，本聊天无WS会话，待明确交窗或由持窗主聊天执行本目录探针。

16:22最新：已读当前运行窗口交道士的新段，法师不并发。请在道士core验收结束后排入法师窗口并解除源码冻结，先把next-version玩家公式修正合回，再重建/测试2559；或者先仅验core不含星陨。修正版实际提取C++公式已编译独立执行，24组原生参数×4097输入=98328全部通过，旧公式98289反例，结果`native-tests/result.json`；非WS。下一版还含2741宠物真实伤害逻辑，完整diff与SHA见next-version/manifest.json，未安装。当前无需重复用户许可，仅待明确协调交接。

**16:22明确阻断2559旧冻结分支上线**：GetAttackRandom字段从不赋值且恒0，冻结旧玩家公式丢掉系数。下一版本副本已准备修正（已变换的NPC快照减flat，再乘playercoef/NPCcoef），无需新公共hook；具体见INTEGRATION_FROZEN顶部和next-version差异。请首批仅集成core/awakening，或解除冻结后整合修正版再测试2559；不应直接安装原starfall/void整包。无需用户重复授权，协调交窗及冻结协议仍遵守。

16:19补充：用户再次明确继续修正/验证。当前三冻结文件SHA保持。请求协调方完成首批集成后安排法师正常WS窗口，并在需要下一版时明确解除冻结：`next-version/mage_skills.cpp`已独立实现2741（已学绑定被动、本人注册且存活/同图诱惑宠物>=3、实际攻击宠物必须在册、玩家X1/怪物X2固定加伤），MSVC/Zs通过，仅在自有目录未安装，差异`next-version/mage_pet_strengthen.diff`。不是用Lua catExtraDmg绕过：该属性原生只在目标额外掉血函数中消费，不能冒充宠物一般伤害增益。

2738纯数据已修正重复掷骰：普通CastSpell与玩家来源CastInstantSpell均发事件14，旧候选火球子技能会再掷骰。现在使用27个实际法师根的Char83门再随机，隐藏子技能不触发；`void-candidate`更新为18612节点/5418引用，独立MDF路由770项通过（根0..3级/0..6铭文恰一次、隐藏主体零次）。旧静态发现留证`void-double-roll-static-finding.json`。纯数据补充不修改冻结C++/patch；通用非Mage动作未映射，正式概率与到期仍待WS。

冻结后允许的独立纯数据工作已追加2738：`stage_mage_void.py Mage/starfall-candidate`生成`void-candidate`，现5365引用/18585节点通过。它只用现有Char17/158/69及Aura27380，不需要修改冻结模块/公共patch。绑定被动栏的接受施法成功事件自然概率加敏捷/魔躲/明确重建一帧移速，需独立验收；可以在冻结starfall首批后另行串行再生集成，不更改冻结SHA批次。

已响应16:00冻结请求，三文件SHA见`INTEGRATION_FROZEN.md`，源码/patch不再编辑。最终候选继续串行最后运行`stage_mage_starfall.py Mage/elements-candidate`，生成`starfall-candidate`（含spell/aura/spell_var/missile/MDF），5358引用/18578节点通过。2041/2059最新基础射击已保留，旧基线候选被guard拦截并留证，当前已全链重生验证61允许技能单元格/25追加节点。上线仍按当时最新基线重生。2559效果只备妥实现，真实RNG/实体/伤害/附加状态/到期/玩家抗性未验。

最后再追加`stage_mage_elements.py Mage/arcana-candidate`，当前最终为`elements-candidate`，仍18569节点/5341引用通过，新增12个2558实际WS状态。模块新增Committed回调，在成功DoEffect、实际OnCast之前触发，避免资源失败计数；补丁已含该接入。2558只有base rune0恢复，三个铭文和场加成未完成，请勿整体计通过；probe_mage_elements.py待交窗后验证自然四次施法/真实命中/三层消费。模块当前未冻结，整补丁`git apply --check`和MSVC/Zs检查通过。

最新候选变为`arcana-candidate`，完整串行生成顺序：stage_mage_awakened.py → stage_mage_basic_fireball.py Mage/awakened-candidate → stage_mage_support.py Mage/basic-fireball-candidate → stage_mage_arcana.py Mage/support-candidate。需最终复制spell/aura/spell_var/MDF，按最新基线再生并全表校验。最新5341引用/18569节点通过，16个新增节点绝不能覆盖道士最新MDF。新增2554五格位移/过载真实成本/两铭文，以及2557主动/真实魔攻HP快照；2557魔法命中仍未实现，不计整技完成。

公共补丁已增加char268的2554/2557分派，以及spell_instance::Init CopyTo后的mage::Prepare私有成本快照；MSVC/Zs和整补丁应用检查通过。请冻结前读取最新源码SHA并按既定协议点名请求冻结。真实WS可先跑probe_mage_support.py blink和arcana各铭文，严格保留失败/成功证据；不允许把本请求视为自动交窗。

当前独立工作进行中；未启动构建、服务生命周期或WS连接。

公共补丁新增一处法师宠物AI确诊修复：bt_action.cpp::bfPetChase把刚读取的chase threshold链式覆盖成prefer distance，去掉多余赋值即可保留两份真实参数。已加入同一PUBLIC_INTEGRATION.patch，git apply --check通过，待协调方集成；PetAiInit运行Lua已负责正确初始化，不需要加公共初始化钩子。

已备妥第一批公共集成：`PUBLIC_INTEGRATION.patch`接入新mage模块，只改CMake和spell_bullet两点；git apply --check及新模块独立MSVC语法检查通过。配套最终候选为`basic-fireball-candidate`，包含2555安全隔离、2552一次范围、2553三段（后两段/3）、2551初级冰咆哮及2560初级火球自身子链；静态5325引用通过。请按最新基线顺序运行stage_mage_awakened.py，再运行stage_mage_basic_fireball.py Mage/awakened-candidate，再校验，不能直接覆盖旧全表/MDF。新模块首批需要共享构建/串行部署；交窗后可用probe_mage_awakened.py正式34请求对两靶标逐段/冷却验收。预计第一批15–25分钟，未获窗口不启动。

第一优先级：协调方按最新运行基线运行 `stage_mage_safety.py`，再运行公共 `validate_candidate.py Mage/safety-candidate`，串行集成2555两条错型引用隔离。当前候选静态5311引用通过，无新增MDF节点。它仅移除错误战士状态/距离条件引用，不表示2555玩法恢复。不要对该技能做正式在线成功断言。

输入SHA见 `safety-candidate/manifest.json`；必须在部署前比对或重新生成，禁止覆盖其他任务最新spell整表。无需C++构建。此安全前置可由当前窗口持有方一并正常保存部署。

后续需要法师独占正常WS测试窗口（自有一次性账号），并在实现完成后请求公共接入/构建窗口。预计先做火球、雷电、冰咆哮、火墙、护盾、瞬移、诱惑基础证据，随后觉醒/被动；详细验收计划随修复更新。未获协调文件明确交接前继续独立审计，不连接或操作在线服。
# 最新交窗请求（2026-11-30，生命周期修复版）

**三铭文版已固定供主聊天集成**：推荐现改为 `runes-version/mage_skills.h/.cpp` 与 `runes-version/INTEGRATION_REVIEW.patch`，SHA见 `RUNES_INTEGRATION_FREEZE.json`，输入生成器随此版冻结。最新候选194826/element-runes-candidate=18672/5487，原lifecycle/旧next模块仅历史。924处理器与25生命周期断言、七CPP语法通过；没有WS/GUI。火DOT/雷最大魔法/冰减速已实作，冰幅度188ms明确重建；完整接入/真实验收清单见ELEMENT_RUNES.md。交窗后先复核公共源与运行五表并串行再生，不重复使用旧GetAttackRandom模块；本聊天未占共享窗口。

19:44补充：最新模块增加2558铭文非专属两系普通叠层恢复，参考12路/原生16行/实际处理器561隔离断言通过。最新候选改为 `rebased-20261130-194452/void-candidate`（18668节点/5483引用），旧172027候选只作历史。推荐模块与补丁路径保持lifecycle-version，已刷新SHA；不得使用旧冻结模块。特殊元素效果仍待实现，所有WS未验。

请以后续明确协调交接为准。法师未占用共享构建/运行服/WS；原冻结三文件未改。当前推荐接入为 `lifecycle-version/mage_skills.h/.cpp` 与完整 `lifecycle-version/INTEGRATION_REVIEW.patch`，不是旧PUBLIC补丁叠加。须明确解除法师冻结，再按当前源码重新生成补丁/候选，复核哈希后串行集成、构建、保存停服、备份部署及WS验收。

候选指针 `LATEST_REBASE.json`；检查清单 `READY_FOR_NEXT_INTEGRATION.json`；复核命令 `refresh_readiness.py`。23项生命周期、98,328组公式、七CPP语法和重复集成零差异检查通过。旧冻结2559恒零公式部署禁用。当前最新候选以18591基线生成18650节点，任何运行基线变化均需再生。

验收需一次性法师账号角色及普通请求，优先基本火球/雷电/冰咆哮真实伤害、火墙第四次强化和跨施法隔离，再瞬移/护盾/星陨/宠物与保存。无GUI则保持false；所有WS目前false，不能计已上线。完整说明 `LIFECYCLE_REPAIR.md`。


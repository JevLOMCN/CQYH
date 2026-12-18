# 法师本轮真实验收收尾 2026-11-30T21:34:21.048360+08:00

30基础根、15铭文装备保存矩阵及所列扩展边界已通过；详MAGE.md与MageLive/ACCEPTANCE.json。当前GS05198B/Gate0C5E0E、MDF18680 READY，所有WS正常关闭。已镜像已验配置到repo、更新skill；未验GUI/发行权重/无权威值边界单列，未冒称全等级全铭文穷举。其余历史如下。

# 六职业技能审核修复

用户要求顺序：弓箭手 → 刺客 → 龙枪 → 战士 → 道士 → 法师。当前分支 `codex/ws-sync-105`，HEAD `3b848ec8`，保留所有既有修改。用户明确要求本轮完成验收并更新文档与skill；前一轮“简单寿命调整无需验证”仅适用于妖影幻形数值，不适用于本轮。

## 当前阶段：弓箭手（2026-11-29）

- `catalog.py` 已导出六职业根技能/参数表到 `D:\1.05\compat-audit-20261127\class-skill-audit-20261129`。当前目录包含公共装备触发/测试技能，不能全部当作职业主动技能；要以职业自身技能、公开学习标记和依赖关系分类。
- `modifiers.py` 按源码v4结构解析modifier_tree.mdf，保留完整树与参数。不是声称反编译客户端。
- 首轮真实WS：自有角色435，空地图174、精确生成5218靶标、正常弓99900070与初始箭袋40202。2040/2041均准备/结束但无伤害，2045有一次0伤害，2050有-18伤害；2043被动不能主动施放，返回1286不能算技能坏了。证据 `archer-baseline-basic.json`。重叠靶标对方向线技能不是有效布置，2040需要另测距离。
- 已定位2041/2056等SmartPos直射：准备阶段仅锁地面，后续modifier101/79要求对象锁，未锁对象时跳过伤害节点。正在构建 `char_spell.cpp` 修复：仅为玩家SmartPos、单体/单格、敌方关系、请求带真实对象的技能保留并校验对象；地面范围/方向/自身辅助不改变。普通与瞬时两条入口均接入。尚未部署与验收，不得标记弓箭手完成。
- 当前构建会话13124（gameworld静态库）；GS/Gate当前运行旧主体19616445.../245B1461...，GS9672、Gate22404。后续需等待静态库成功，再独立链接和正常部署，不能直接覆盖在线EXE。

## 下一步

### 首轮部署后的实际结论

- 单体 SmartPos 目标锁修复已构建并正常部署，GS21608/Gate14044；清单为审计目录 `class-skills-archer-candidate-20261129-deployment.json`。后续 `archer-basic-repeat.json` 四次2041请求均产生真正命中结算，其中两次闪避、两次扣血-9/-7；不能把正常闪避0伤误判为无法命中。
- `archer-active-baseline.json`确认2044/2047/2049/2052/2053/2057/2058缺少行为，2056有射击但没有后退。弓箭手尚未完成，其他五职业尚未进入逐项验收。
- 当前1.05技能备份的modifier编号与现用v4树不对应，直接恢复会把角色技能接到怪物/弹体节点。已经保留原树并追加隔离候选：翻滚射击近身后退4格；2049神恩/风行两段独立状态。使用现有X1/X2及实际WS aura元数据，保持消耗/CD；尚待候选部署和行为验收。
- `ModifierChar_065`的锁定类型比较笔误、未初始化坐标和成功返回值已在源码修正，尚未编译部署；不将它列入已生效的首轮修复。

### 第二轮（弓箭手状态及陷阱）

- `archer-protection-candidate-deployment.json`记录正常重启后的配置；GS24408/Gate2000。真实测试发现2049同Type0状态默认不共存，风行被拦截，已修改新建Aura的SameType规则为coexist并从自有fixture请求原生reload all，未重载modifier树。
- `archer-states-open-final.json`、`archer-states-rune1.json`、`archer-states-rune2.json`均成功：60级自动学习原生rank3，基础/御风神恩3000ms、神恩印5000ms，三者风行均12000ms，真实创建和移除时间吻合。均收到真实49位移包，开放区域后退4格；Mir_In01入口背后有墙，不能把导航阻挡判为逻辑失败。早期探针漏跟踪49包，已纠正，保留早期失败报告。
- 仍需证明风行实际速度/御风攻击属性变化及回滚、神恩仅闪避物理攻击；仅状态包与计时成功不等于全部效果已验收。
- 连环暗雷隔离候选 `archer-mines-candidate`已追加原生实体/触发/伤害/减速区域节点，基础及冰霜消耗陷阱、旋刃保留并按原生2s间隔伤害。五个前方连续格为重建排列；冰霜减速6帧相对基础3帧为明确记录的增强效果重建，未冒充官方modifier数据。待部署验收，不计完成。
- 新增missile modifier23只对原生scanner已过滤目标施加Aura，不制造伤害包；gameworld构建通过。独立链接会话62622，候选目录 `class-skills-archer-mines-binary-20261129`。部署须与新MDF同时正常重启，不能仅reload all。

### 陷阱部署与新增效果候选

- `archer-mines-candidate-deployment.json`已成功部署陷阱与ModifierChar065/ModifierMissile023，GS24500/Gate4576。`archer-mines-stationary.json`基础、`archer-mines-frost.json`冰霜、`archer-mines-blade-v2.json`旋刃均通过真实WS：各五个480帧独立实体；基础/冰霜伤害-6/-8及96帧后续区域；旋刃多次伤害-6/-11/-9等，无减速状态。初期站位未覆盖单格触发区的失败报告保留，不能当作最终版本结论。仍未GUI观察模型、未完整等待30s自然到期。
- `stage_archer_veil_volley.py`候选补2053万箭齐发900ms扩展施法扫描/X1伤害；2058夜幕四铭文状态、受击触发20580子技能/1500ms隐身、11s触发限制、攻击提前破隐与两种3100ms闪避爆发。绽昙印前置+2敏捷/+1000魔闪是明确记录的重建数值；没有声称源服完整实现了其说明。
- `stage_archer_guard.py`基于上述候选补2052守护箭羽：沿用X1状态时长、C#各等级减伤系数写入原来空的X2；反击仅玩家来源，排除三个反击子技能防递归；子技能沿用原X1/X3伤害与X2减速时间，1s触发间隔。隔离输出 `archer-guard-candidate`，包括spell_var.txt；需真实效果验收。

### GS24500正常退出清理异常（必须保留）

- 21:10首次部署guard候选，Guard正常保存停服，GS在清理地图66时异常；helper拒绝替换任何文件。未强杀、未并发启动同实例。
- 本机CDB以`-pv`只读附加取栈，原始证据`shutdown-24500-*.txt`。原EXE无PDB；从完全相同链接输入补出MAP，并比较`.text`75637760字节完全相同，得到可靠地址对应：CAuraList::UnInit+0xc2 → CCharacter::UnInit+0x189 → CNpc::UnInit+0xff → CRegion::UnInit+0x32a → CScene::UnInit+0x2f3。Aura类型循环索引33，链表节点指针高位含0x100055c1；仍未确定写坏来源，不能通过添加空指针跳过就声称解决。
- 最终日志确认C0000005地址d495f322，转储写入15,868,711,741字节，21:20:32旧GS自行退出。后续附加Win320x87是进程已退出，不是权限被拒绝。
- 21:20后再次执行正常生命周期并部署guard候选，会话88272启动中。必须等待READY后继续真实测试，不能把前次失败写成配置已部署。
- 调查使用了reverse-engineer-anything skill的可用性边界：REA工具未连接，本次证据来自本机CDB及已验证代码段相同的链接MAP，不能标成REA工具结果。

### 21:45继续交接点：仍在弓箭手，不可宣称六职业完成

- `archer-guard-candidate-deployment.json`第二次部署成功，当前GS10592/Gate17236，READY。`archer-volley-fixed.json`2053真实伤害-6；`archer-guard-base-repeat.json`、`archer-guard-rune2.json`成功：20520/20522状态7000ms，分别出现20521/20523反击与10364限制奔跑2000ms。早期guard首箭被正常闪避，已让探针保留概率并重复正常攻击，不修改命中判定。尚需对比真实减伤数值、NPC不触发反击、双方盾不递归、状态到期回滚。
- `archer-veil-base.json`未通过：2058状态已出现，但根rank3触发隐藏子技能20580时只配置了rank0，ModifierBullet038找不到模板。已修CSpellConfig新增FindTriggeredSpellTemplate，只在内部触发且最高等级0、CanEquip0时回退常量零级；玩家学习/手动施法仍用精确等级。四个bullet子技能入口、Missile子技能、Char205接入；bullet12也改取注册事件根技能等级。尚未部署，所以夜幕尚未验收成功。
- 新增generic bullet139：检查节点为Character后，把角色图应用到真实caster/target，供箭魂转换使用；新增char264：配置pending aura原生duration/interval/delay；char69在没有施法对象时从事件或pending aura保留根技能ID/rank。这些均是原生效果，不模拟命中/扣血包。
- 隔离候选链：`archer-precision-double-candidate` → `archer-focus-candidate` → **`archer-mark-push-candidate`**。最后一份包含全部前两份，文件为spell/spell_var/aura/MDF，MDF17390节点。精准打击自动装备被动槽2并加准确；碎甲、两次闪避后的准确提升、飞蝗额外伤害；二连射击自动槽3并接概率子箭、冰羽区分玩家/普通怪/Boss、驱魔扣MP、双刑普通怪增伤。凝神自动槽4，使用实际WS20510..17各支箭的独立Aura，不合并成一个四层状态；四箭消耗及神启三箭、猎心提高攻击上限、凝魂25%怪物加成、按原rankX3/X4空闲恢复计时且命中刷新恢复等待，卸装清理原生状态/事件。全部尚待部署和效果验收。
- 最后候选还补2044四种标记、玩家来源伤害放大/弓额外伤害、铁索减速、汲灵每攻击者1s恢复限制、失神目标玩家及周边普通怪控制；保留现有X1/X2及汲灵X4，缺失X3/X4按C#百分比/固定增伤补空位。原生新增标记反隐：按Aura OnAppend图中cmi224识别并移除已有隐身、拒绝新隐身，其他Aura先检查有标记才遍历图。
- 2046击飞候选接X1格数、参考3帧/格、玩家10s20462免重复击退标记、风缚X2减速、穿杨按X2概率/普通怪且真实击退后以正常damage effect执行致命伤害。ModifierBullet003旧14节点全部param3=0、速度750..2000cm/s，已统一正确换算为frames/grid；新增mode1直接格数/帧参数，3206原有换算公式保持。
- `validate_candidate.py`对最后候选检查4158个引用，新错误0；发现**未改动的法师2555**：OnPrepare12800是Bullet节点，BeforeEffect7430是Character节点。记录为baseline warning，须到法师阶段修正真实图。为防止误接直接写错对象内存，已在CCharacter::ApplyModifierTree/Rollback和CBullet五个生命周期钩子加类型保护。未声称这已经证明GS24500清理损坏的写入来源。
- 最新C++额外接2056回风印：真实首次扩展施法时刷新自身技能CD，原生事件冷却2056限制15s并参与保存；UI使用20562聚气回风Aura。当前最后候选尚**未包含20562 Aura模板**，所以这段不会提前激活；需在下一份射击/翻滚铭文候选导入20560/20562/20564并补其余效果。
- 最新静态gameworld构建会话44366已成功（包含上述C++最后修改）。独立链接 **17082** 运行中，目录 `D:\1.05\compat-audit-20261127\class-skills-archer-passive-binary-20261129`，新stage_binary.py明确/DEBUG:FULL和/MAP；以前/PDB参数没有/DEBUG所以无PDB。须等链接通过，再用deploy_data.ps1的BinaryCandidateDirectory与配置一起正常重启；不能直接覆盖在线EXE。
- 待补的弓箭手主要项：2057万箭穿心多箭选敌/同靶衰减，2045散射范围及铭文，2041/2048/2050/2055/2056准确的flat/coefficient和附加效果，2056闪灵/明心/回风/疾风铭文；2054火凤范围、多目标/弹道实际反馈；上述所有新增被动/标记/击退/反隐及夜幕完整真实WS验收。然后才能按顺序继续刺客→龙枪→战士→道士→法师；文档与已安装skill最终完善还未完成。

1. 弓箭手逐项核对命中、弹道、被动/主动、铭文、地面技和位移。正确设置与目标的距离；只清理本探针生成的NPC，不使用killall。
2. 检查实际WS客户端表和C#技能定义/命中描述，区分客户端表现与服务端实际伤害。不可看到单个特效包就宣称GUI弹道已看过。
3. 按指定顺序进入另外五个职业，尤其核对召唤模板、出站实体/外观协议、位移通知与技能掉线。按证据修复，不复制妖师专用白名单覆盖全部职业。
4. 实现/部署/验收后更新此记录、WS_CURRENT_PROGRESS、手册与已安装skill；明确剩余边界。

## 工具与环境

Python `C:\Users\Administrator\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe`。VS2022/Debug工具集14.43.34808。独立链接模板审计目录 `stage_world_services_statue_final.py`，需新候选目录，不覆盖旧阶段证据。生命周期 `D:\1.05\server-runtime-ws\ws_runtime.py`。源码技能 `Documentation/skills/cqyh-ws-gameplay-repair`，安装目录 `C:\Users\Administrator\.codex\skills\cqyh-ws-gameplay-repair`。

已知退出清理异常GS17760曾延迟退出；不得强杀。此前原生reload all后GS9672也产生37037B dmp（20:06:12），后续需核对原因，不能声称reload无任何异常。真实玩家192在线施法记录存在，不对其做fixture修改。

### 22:29继续交接点（仍在弓箭手）

- 当前仍为 `codex/ws-sync-105`。其他五职业尚未按序进入验收；本轮不可写成六职业完成。
- `archer-mark-push-candidate`首次部署会话18132因旧GS10592正常退出异常而拒绝替换，未部署。只读CDB确认同24500一样停在CAuraList::UnInit。10592自行退出后，部署`archer-shots-candidate`与`class-skills-archer-passive-binary-20261129`成功，GS20492/Gate23972。
- shots候选MDF17441，保留各技能自身X布局，补2041/2048/2050/2055/2056固定值+倍率；2056导入20560/20562/20564，闪灵2s敏捷、明心填满对应凝神相位、回风15s刷新限制、疾风3s使用原X3速度百分比；2045箭雨排除凝神回调。基础枪/隐藏2059学习边界不等同坏技能。
- 夜幕v2仍失败：FindTriggeredSpellTemplate依赖GetHighestLevel，但SetSpellTemplate旧式`if(nHighestLevel = 0 || ...)`配合缺省最高等级1，未登记实际零级模板。已修为map缺项或等级更高才登记，玩家精确学习逻辑保持。配对`archer-child-cache-candidate`（凝神TimeCover=0保证状态转换/刷新）+`class-skills-archer-child-cache-binary-20261129`部署成功GS12464/Gate13096。
- **`archer-veil-base-v3.json`成功**：自有475/476，20580八秒、受击20583隐身1500ms和20582限制11s，真实攻击提前117移除隐身；同时20430真实附加箭-23，基础2041-19。不能把其他铭文也标成通过。
- **`archer-mark-push-base-v2.json`成功**：自有478/479，20440标记30s，2046真实49包位移，伤害-25，无业务错误。20462在候选中故意双端隐藏，第一版探针错误要求116，已经纠正；免重复击退仍需第二攻击者独立CD的实际阻挡测试，不能仅靠这个报告认定验收。
- 凝神v1/v2都只出第一箭魂。有限诊断日志显示20519 interval=0。原因是**本轮新增Char264与既有attr_modifier.cpp私有妖师264分发冲突**，并非计时器本身算错。已将新计时节点改265，保留264妖师入口，并增强validator拦截Archer_节点用264；不能删除私有分发。诊断日志源码已移除（12464旧二进制仍有有限日志）。旧v1/v2失败证据保留。
- 新C++已构建：Bullet140原生万箭穿心选敌（优先同对象类别不同敌人、否则原目标），2箭/幻羽3箭；对重复目标各箭（含主箭）在最终伤害阶段用子技能X4（现7000）衰减。临时策略存储不改持久化布局，Init/UnInit清理，进程生命周期registry避免静态析构顺序问题。原始WS说明指定2041/2048/2056触发，不误用散射/穿刺。
- 新C++还修CBullet::OnCreate重复把Y写入X：`GetTargetPt(m_llTargetX,m_llTargetY,m_llTargetZ)`；空灵印在2041真实命中后读取2048当前铭文4及X2概率，减少2048及其原生组4 CD两秒，未降低正常命中概率或强制触发。
- 最新独立二进制 **`class-skills-archer-rapid-binary-20261129`** 链接成功（会话79627），配套完整gameworld构建和主程序`/t:ClCompile`均成功，GS主程序对象也已按最新头文件重编译。stage_binary.py默认/DEBUG:FULL、/INCREMENTAL:NO，匹配PDB；仅`--map`时再输出巨大MAP（原MAP659MB，没必要每次生成）。不覆盖在线EXE。
- 新配置链`archer-rapid-candidate`→**`archer-effects-candidate`**：后者MDF17494/引用4243/新错0，包含265箭魂timer、万箭穿心、散射90度8格3/4目标、三刻补参考flat15/20/25/30和倍率1/1.1/1.2/1.3；箭雨保留本身X1倍率/X2固定值及地面区域。补强袭原20481子技能溅射；破灵印原X2的HP+MP灼烧（10s、2s间隔）、穿刺原X2纯HP灼烧及震穹按原X2百分比减速/参考6s+rank秒。连续强袭玩家5s保护50%是**明确重建数值**，参考Buff无有效减伤系数，不可冒充恢复官方。
- **部署会话65273当前仍在等待READY**，将archer-effects-candidate与rapid二进制配对；最新已启动GS17252/Gate13328。必须等会话完成后再测。各manifest保留input hashes、备份和实际SHA。

#### 退出稳定性证据，尚未解决

- GS20492再次异常，这次匹配PDB只读CDB定位**CCharacter::UnInit清理m_RegEventMap[12]**，NPC0x10004269，this=0x247bfe4b608；表头指针被写成0x100055bfc47fdf20（高位看似另一个NPC ID），未确定写入来源。该NPC的Aura清理已经过了，不能继续把所有异常说成同一Aura位置。`shutdown-20492-{symbols,npc,layout}.txt`。20492转储6.98GB不完整，CDB提示缺system info，不可作为有效离线栈。
- GS12464本轮走完场景清理，日志22:26:11“GS has exited”，但之后最终析构仍异常；22:27:26记录C0000005/地址0x7ff753ae26de，自行退出，无强杀。`gameserver64_d_12464_2026_11_29_22_26_17_804.dmp`2.32GB为有效dump。正在离线CDB会话**92031**加载其匹配child-cache候选PDB并`.ecxr;kb12`，输出`shutdown-12464-offline.txt`，请等待并继续定位。不能把“GS has exited”日志单独当干净退出。
- 主程序OBJ先前16:52，gameworld21:31，已增量重编译主程序所有TU，作为排除混合头文件/模板实例的必要步骤；未证明这就是损坏来源。最后新候选是否正常退出仍未验证。

#### 直接下一步

1. 等65273 READY、92031离线栈；最新candidate验证已经成功，不需要重复全库扫描。
2. 用`probe_archer_passives.py`复测265凝神四相位空闲恢复+二连/凝神真实子箭；自有账号，正常概率最多60次，不改真实192。
3. 新写/完成万箭穿心单靶及多靶、散射/穿刺/火凤多目标、HP+MP持续效果、翻滚各铭文、标记/反隐/免重复击退，以及2049属性回滚/物理闪避对照。
4. 然后依次刺客→龙枪→战士→道士→法师。静态额外发现旧节点12451/12465将Char26回调注册到Bullet事件10（2067/2069），当前TrigBulletEvent已有类型拦截所以不当成已证实内存写坏原因；到龙枪阶段修真正机制。法师2555两处错类型依然baseline warning待修。
5. 最终完善runbook/current progress/repo skill/home skill；现在只有工作记录逐步更新，尚未做最终文档交付。

### 22:45：已定位并修复退出异常根因，弓箭手还在最终验收

- 不是盲目归因编译混用。有效12464离线转储确认CScene析构时区域指针变成0x10011896等NPC ID。进一步发现**上轮WorldServiceFix/stage_spawns.py使用900000+npc作为单点刷新ID**。场景固定`m_SingleNpcObjID[1024]`，CScene::_LoadNpc未校验ID；11张图17个新点的ID约90万，加载后越界写入邻接场景/实体内存，并迫使静态表分配90万槽。
- 已修生成器采用地图原有最大ID+1并小于1024，保留既有ID。`stage_spawn_indices.py`只将这17个错误整数改为合法ID；所有模板/坐标/AI/朝向/复活时间和其他SCN字节不变。候选`archer-spawn-index-candidate`含11个SCN与清单，主技能配置原样复制，helper现支持清单scene_entries、输入SHA/备份/回滚。
- CSceneFileMgr::_LoadSingleNpc增加记录大小、ID范围/重复校验，额外点也校验；CScene::_LoadNpc写入前再校验静态点数。新增纯策略`single_spawn_policy.h`和高风险边界回归`test_single_spawn_policy.cpp`，实际cl编译运行通过，覆盖负数/1024/实际905657/1023合法/重复ID。
- 通过构建、独立链接并部署`class-skills-spawn-index-binary-20261129`，GS5336/Gate11496 READY。**首次正常停服验证通过**（会话18840）：约10秒保存停服，5336进程消失、无5336.dmp、无C0000005。仍有BTNod池freeSize和SimpleNet残留session两条析构告警，保留，不宣称零告警。
- 用户追加“请继续工作完成任务”，仍继续本分支，不应重新问授权或就此交付结束。
- `archer-passives-v4.json`：自有481，准确7→17，四相位20510..13按timer正常恢复，20430与20511真实附加箭。**后续发现该探针未验证满魂消费**，不能将此旧通过报告当完整凝神验收。
- `archer-rapid-base-group.json`观察到20571/20572分别命中不同自有NPC，-19/-19；报告失败原因是探针错把rank0的5s当60级rank3时长。已改读取当前rank3配置，实际基础8s、积威12s、无隙rank3CD20s，不能再写固定5s/9s/26s。
- `archer-rapid-base-solo.json`暴露真正玩家不命中：9个Rapid子技能原TargetObjectType=2（仅NPC），有94/96空目标，没有97。`stage_archer_rapid.py`已补TargetObjectType3，当前候选`archer-final-candidate`同步修正。
- 同时发现**ModifierBullet_042**无条件GetFirstAura(param1)，param1=0时提前退出，所以凝神节点(0,31,0)没有按类型消费，满魂会重复出附加箭。已按Char60语义将精确ID移除包在param1>0中，保持原非零ID语义；后续类型/组清除正常。已构建成功。探针新增每次20511必须对应真实满魂实例117移除断言，旧v4未满足此完整边界。
- `archer-final-candidate`MDF17508/引用4263/新错0：Rapid子箭支持玩家+NPC；神恩覆盖原生物理1/刺杀4/箭术5，魔法和道术不变；清心印25%额外箭魂概率为明确重建（客户端无概率变量），满魂只积魂不额外再伤害；原有技能每等级时长/CD保持。生成脚本同步修正private265、TimeCover0、箭雨mask7、物理三种类型和ClearMind，保留重建说明。
- **当前服务已正常停服**等待最终二进制，独立链接会话**26680**运行中，目录`class-skills-archer-final-binary-20261129`。等其成功后用deploy_data.ps1配对`archer-final-candidate`恢复READY；无需再改11张SCN（已部署且合法）。不可服务离线就结束。
- 新探针已写未运行：`probe_archer_rapid.py out rune [group]`（已纠正rank时长）；`probe_archer_area.py out skill rune`（2045三/四目标、箭雨不消费满魂、2054火凤）；`probe_archer_effects.py out skill rune`（2048r3真HP+MP灼烧、2050r1灼烧、r2减速与到期属性回滚）。所有只操作自有角色/精确NPC，失败需修完而非仅留报告。
- `probe_archer_passives.py`换图41被gm.drain提前读走，观察已改为先检查本轮已收41再wait；不是游戏换图故障。265计时已经实际通过，Bullet42消费仍待新版复测。
- 接下来：等26680→部署READY→强消费断言/玩家与多怪附加箭→散射/火凤/持续效果→剩余铭文与仇恨/位移，然后才能进入刺客、龙枪、战士、道士、法师。最终runbook/current progress和home skill仍待全任务后完善，当前只有工作记录及时更新。

### 23:10：弓箭手已通过项及穿刺定位

- final候选部署成功，旧GS15464/Gate24004。六组Rapid万箭穿心验收分散在suite-rapid-224711、rapid-base-group-cleaned.json、suite-rapid-225245；开放地图及失败探针遗留靶造成的组内目标断言错误已改用空174地图和准确所有权清理。三个特殊Rapid变体及基础/幻羽单靶、多靶均已有通过报告。
- suite-area-225404五项均通过：散射基础/四目标/三刻/箭雨及火凤；箭雨不消费凝神、不触发二连。archer-passives-v5实际满魂117移除与20511次数匹配、二连箭真实伤害通过，旧v4不作为完整消费证据。
- suite-effects-225706强袭破灵通过，五次HP -8且MP周期下降。穿刺灼烧失败：本次发包坐标已证实29360,16752正确，目标未被扫描，不能当作灼烧已完成验收。此前把普通CastSpell方向初值误读为0，实际为角色FaceDirection；已撤回未构建的CastInstant初值改动。
- 仅为定位添加Char70和GridLine有界诊断（每处最多8次），必须在定位后移除；已构建/独立链接class-skills-pierce-diagnostic-20261129。配对archer-direction-diagnostic-candidate（数据与在线相同）正常停服部署会话38055当前等待READY，GS23488/Gate24296；不可并发起第二套。
- 凝神其他铭文探针首轮未进战斗：suite-focus-230635因创建角色未完成失败，需重新运行并核对创建错误；不是技能失败。其他职业仍待顺序进入，最终文档/skill尚未交付。

#### 23:17：穿刺定位结论与公共坐标同步修复

- 原生诊断证明射击方向1024正确，但扫描中心X由119996416变成120127488：角色实际被挪开一格，并非面向计算错误。CRole::_On8SecMainLoop会对重叠实体执行_GridMove与ForceSyncPos；开放出生地图的怪物可与GM坐标重叠。
- **公共缺口：Gate未编码G2C_SYNC_ROLE_POS/native44，external_message_handler.cpp将Unsupported直接压掉**。不仅探针，真实客户端也看不到这次位置纠正；因此不是只调整测试掩盖问题。
- 本机REA doctor显示注册漂移/无可用provider，不修改用户MCP配置。使用既有只读离线PE脚本+dumpbin核对固定SHA Shipping：g2c_sync_role_pos字符串RVA1db6a38，注册xref d5284e→handler d37200。后者读取actor@2、XYZ@6/8/10、方向@12；广告表44长度15。输出shipping-sync44-tail.asm，证据属于普通离线反汇编，不冒称REA输出。
- 已写ws_protocol.cpp显式15字节字段转换，严格校验原生大小/非零角色ID；新增协议边界测试。Tracked补44解析；effects探针先等原生位置稳定，并按真实坐标重排对角fixture，不改变游戏寻敌或伤害规则。临时Pierce日志已从源码移除。
- 当前gameworld/test_ws_protocol构建会话9382，Gate仅ClCompile会话41686；准备class-skills-sync-position-binary-20261129，同时隔离链接GS/Gate再正常部署。运行中仍为诊断GS23488/Gate24296。focus重试会话65905，部署前需等其结束。

- 23:20重新核对：分支仍codex/ws-sync-105，当前HEAD为1480848c（22:43:30已有“弓手技能第一版”等提交），此前记录3b848ec8仅为本轮起点，不能继续当当前HEAD。未进行切分支/提交/回滚。GS13620/Gate24264 READY，公共44转换部署成功，remaining会话60982正在复测。focus-suite231451三种铭文全部通过。

- 23:23：坐标纠正版本正常部署READY；suite-remaining-231817的穿刺灼烧、穿刺震穹减速/到期速度回滚均通过。对角caster29328,16688/target29392,16752在主号与观察者镜像一致；此前旧包压掉后旧显示29296不能继续用于安排直线靶。剩余铭文验收会话60982继续运行，未进入下一职业。

- 23:23：position-correction-live.json自有528/空174地图制造重叠，收到真实15B WS44，坐标32592,3600→32624,3600，方向5120；无业务错误，公共同步闭环通过。remaining231817穿刺两项、闪灵和明心翻滚通过；回风527及529重登第二箭失败，详报evasion-return-failure-detail.json错误1306=errSpellNotReady。已定位本轮原实现仅清技能自身CD而未清2056实际Group8（15s）。按原生刷新语义补清当前技能声明的组，保留独立saved eventID2056的15s触发限制，构建87810中。其他项从evasion-gale续跑会话29009；部署前等结束。

### 23:34：回风已通过，击退重复链已修

- archer-push-candidate + class-skills-return-wind-binary-20261129已正常部署，GS20420/Gate23312 READY；Gate仍是上一轮公共44修复版。MDF17510，新引用错0。回风修复仅补当前技能声明的group cooldown重置，独立15s触发event不清。
- suite-fixes-233023/evasion-return.json自有547通过：首次翻滚、正常保存重登、第二箭成功，等恢复动作结束后第三箭精确错误1306（冷却未好），且第二箭前无其他错误，验证保存的触发限制没有丢失。
- suite-remaining-232311：疾风翻滚、神恩箭术/物理近战阻挡、魔法不被阻挡、风行6/7/18/19属性回滚、夜幕三铭文与标记链锁均通过。此前protection-stab探针使用1530实际是物理1，已正确改名melee，不冒称实测物理4。
- 风缚最初失败是真配置问题：2046 base/rune2/rune3仍沿用BeforeEffect16934→16935（1x伤害+无条件300cm击退），先把目标置于被动位移；AfterEffect新增击退无法再启动，免重复击退/减速没有执行。stage_archer_push_cleanup.py隔离追加两个纯伤害节点，四变体BeforeEffect统一纯伤害（rune1保留X2固定加成），保留AfterEffect原链、当前X1格数与正常命中；旧MDF字节不改。stage_archer_mark_push.py原生成器也同步避免恢复这个旧击退节点。
- 新版mark-spirit实测已出现20461/10000ms；报告仍因位移49目的地与起点相同失败，原生日志确认该方向第一步被地图阻挡（duration0）。这不是用减速状态冒称位移成功，已改用此前翻滚证明可走的29328,16688→29328,16592方向，重跑会话53831；后续还含第二名攻击者10s免重复击退及17个刷新点回归。
- 当前HEAD1480848c，同一分支未切换。仍在弓箭手，下一职业刺客尚未修改。临时Pierce日志已移除。主文档的六职业进度入口已补充，但最终skill完善尚待完成。

### 23:42：弓箭手核心闭环收尾，进入刺客

- suite-fixes-233207四项继续全部通过：风缚减速+真实位移、晕眩标记、独立第二名攻击者10s免重复击退且到期可再次击退、11图17个改ID后的原NPC点全部出现。archer-mark-heal-live.json自有558/559：基础箭+两Rapid箭+凝神箭四次真实伤害，仅一次104回血30，HP894→917上限917；标记一秒限制有效。上轮墙体阻挡报告保留，不冒充已产生位移。
- 弓箭手核心WS验收已完成，GUI仍false；未逐一做所有概率铭文的定量平衡统计。当前prod仍archer-push-candidate/GS20420/Gate23312。开始按用户顺序第二职业刺客，龙枪/战士/道士/法师仍待。
- rogue-baseline.json自有560完成1530/1536/1537/1541/1542/1546/1547基线。1536实际-3并有49、1541实际-6；1537只扣蓝不移位，1542/1546/1547没有实体或效果。1530的零伤害flags4为正常闪避，不能直接当作攻击实现坏了；CBullet本身有默认武器伤害。
- 已写未部署：CCharacter::BlinkTo和新Char266（不占用私有264），原生_GridMove更新格子/区域引用，落点必须可走且不占用；不遍历中间格、也不在施法栈中RemoveRole/AddRole，角色用已验收WS44同步，NPC用原生Stop同步。对应enum追加266，validator上界267并扩大私有264冲突检查。构建会话73731正在全量gameworld；仍需GS主对象ClCompile、隔离链接、配套技能配置与真实验证。
- 刺客配置仍未写入/部署。1537参考文件名“鬼灵瞬步”，参考距离rank0..3=3/4/5/6，移形+1；现原生MaxGrids21/空OnCast，需要配置纠正。潜行1532及精通1534钩子全空；潜行15320/21/23/25等Aura当前原生缺失。影卫NPC2491/2492/2494/2493原生缺失，客户端四模板均存在、ActorType5，AvatarTemplate AG_SummonsAD.Monster_Hum_AG_M_Thief_01；参考影卫固定不移动，不可错套跟随战魂AI。后续必须按该真实模板和生命周期/分摊伤害机制实现。

### 2026-11-30 00:00：刺客首组已部署，联机验收中

- 保持codex/ws-sync-105/HEAD1480848c。当前部署rogue-attack-types-candidate，GS14816/Gate5176 READY（启动日志仍在2026_11_29目录）。独立二进制class-skills-rogue-core-binary-20261129；正常停服部署会话36981结束成功。新候选MDF17596/引用4364/新错0。
- CCharacter::BlinkTo+Char266已实现，直接_GridMove并校验目标格，不RemoveRole/AddRole；Role发真实WS44、NPC发Stop。1537地面点忽略当前锁定对象；rank3/4/5/6格、移形+1，保留实际WS冷却/MP；脱兔按现X1/X2加速并回滚。
- 新Char267定时检测潜行的邻近玩家，参考C#是Chebyshev距离<3且排除同队/同会/结盟会，不依赖当前PK模式，也不错误扩成任意NPC靠近就破隐。新增rogue_stealth_policy.h只移除15320/15321/15323/15325；成功RunTo和_OnUseItemSuccess调用，其他职业隐身保持。潜行Aura通过原生125ms timer、真实224隐身、14施法成功事件（排除1538冷酷/1532自身）、到期回收；血隐15323退出后获得15324，下次命中加现X2固定值、消耗一次、加15326参考残影表现Buff。此固定值解释与C#百分比布局不同，清单已明确重建边界。无竭按现X2恢复百分比HP，待真实受伤验证。
- 精通1534自动槽3、准确X1、普通攻击对NPC额外固定X2；混乱印X3负下限/X4镜像正上限作用刺术12/13。其他精通铭文触发仍在后续阶段，不冒称整个刺客完成。
- **刺术/箭术公共根因**：实际WS数据普通刺客攻击1530/旋风腿/飞镖为4，弓箭技能为5，旧原生许多写成1，装备和铭文的12/13或14/15无法进入正确伤害表。stage_attack_types.py仅在已审核职业mask4/8中按相同ID/rune的真实客户端4/5类型恢复159行；保留被动占位类型（如1531本身1），其他职业未提前改。风行印两条本轮节点17058/17059由physical6/7改为实际archery14/15，原生成器和防护探针同步。
- 同时修CBullet::_OnCreateDamage旧s_ParamE四元素数组被AttackType4/5越界读取，改为魔法/道术+1、其余0的显式表达式，旧0..3取值保持。gameworld/GS主对象按最新header均构建成功（29970/57843/11497），隔离链接24425成功；没有碰在线EXE进行链接。
- 当前真实验收会话44783：run_skill_suite.py rogue-core，首个瞬步基础已跑到下一角色（具体通过以summary.json为准）；新工具probe_rogue_core.py覆盖落点真实44/无重新进场、超距1303、冷却1306、脱兔速度回滚、精通/混乱刺术属性和真实伤害、步行/冷酷不破隐、跑动破隐/血隐一次消费/自然到期。完成后run_skill_suite.py attack-types回归弓手风行14/15、原生刺术4闪避分支、Rapid、散射和穿刺灼烧。
- 新首组不包含影卫/烟雾/毒药/暴击炎龙火镰连击/冷酷保证/魔刃/猎命、鬼灵传灾火径和额外精通铭文。必须继续开发，不以这次候选当刺客收尾。后续仍为龙枪→战士→道士→法师；文档/skill最终完善尚待全任务完成。

### 2026-11-30 00:17：公共攻击类型回归通过，刺客连击部署中

- rogue-core全部10项跨suite-rogue-core-235955及suite-rogue-core-000328通过；血隐首轮失败是普通怪占用步行格，探针按实际实体占格选择相邻可走格后，剩余血隐/无竭/到期三项通过。
- suite-attack-types-000450五项全部通过：真实箭术风行14/15与速度回滚、刺术4防护、Rapid、散射、穿刺灼烧。不能再引用旧type1近战报告充当刺术4证据。
- rogue-stealth-proximity-live.json自有581/582通过：真实3201受伤HP1134/1162，潜行无竭回血至1162；和平模式无关系玩家从5格移近2格后破隐，远处不破隐，业务错误0。
- 新增rogue_combo.h、Bullet141及Char268；Crit被动槽2监听真正event10伤害后，以当前已学父技能rank/rune计算1530→暴击15310→1930→炎龙15350→1931→火镰15390。不占第四个不存在的被动槽、不把1530包擅自改技能ID。配置利用原生NextSpell创建非持久隐藏技能，原生SwitchSpell每次施法选择当前父技能等级和铭文，检查/消费各自readyAura，冷酷仅准备实际已学链。
- 参考readyAura15s；冷酷15380/表现15383为9s+每级3s，以新增X4传入；灵光CD采用现X1写入satSelfCoolDown。保留实际WS概率X1、伤害X2，炎龙rune4按说明和参考必触发。特殊铭文追加伤害/残像/灼烧/冷酷突进致残等未在本阶段完成。
- gameworld构建28101通过，GS主对象ClCompile通过；隔离链接74573通过，class-skills-rogue-combo-binary-20261130。rogue-combo-candidate MDF17636/4414引用/新错0。正常部署会话14049运行中，需等READY后probe_rogue_combo.py验证，不可停在仅构建。
- stage_rogue_blades.py已写但未生成部署，需连击部署验证后再从实际在线配置生成后续候选；当前只作为待开发脚本，不计完成。

### 2026-11-30 00:32：连击/魔刃/毒药已联机通过，影卫构建中

- 连击候选rogue-combo-candidate部署14049成功：GS18640/Gate22900。rogue-combo-live.json自有583/584：冷酷18s、三ready15s；1930/1931/1932真实伤害-23/-29/-38并各自117消费；无标记和重复消费后均正常1294拒绝，不踢线。rogue-combo-natural-live.json自有591/592：正常概率10次基础攻击获得15310，1930真实-24，炎龙rune4必得15350，无额外业务错误。
- rogues-blades候选部署23183成功：GS17188/Gate4436。base585/586两次真实脉冲-26/-28、8s到期停止；续航587/588为11s，移开主人旧位置停止伤害，移近新中心后恢复伤害；流血589/590已出现，但旧配置只是替换并非叠层，后续候选补正。Monster50%额外脉冲为明确重建，不是恢复官方数值。
- 当前在线rogue-poison-candidate，部署71951成功，GS25044/Gate11104 READY，仍为连击二进制class-skills-rogue-combo-binary-20261130。新增毒药30min涂层/正常攻击按原X1概率，基础1s仅步行、鹰目额外原X3敏捷；普通怪非Boss15304每秒固定3、5s、3层；血煞原X3每2s/10s不叠层；星裂现15336子技能X3是系数3500而非固定3500，已避免误用。制约仅6s标记、反应瘫痪和技能禁用未完成；心妒召唤伤害、星裂短涂层仍待，不能当全铭文验收。
- rogue-poison-npc-live.json自有593：真实正常概率触发，五次-3HP，错误0。eagle594/595敏捷15→8→15通过；blood596/597四次-9通过。probe都不强制命中/触发、不GM伤害。
- 同批修魔刃流血低等级系数2000/3000/4000/5000及真正StackSameIdSameCaster=2。rogue-blades-bleed-stacking-live.json自有598/599，真实119扣血-4/-8/-12/-16/-20，118层数2/3/4/5及上限5通过，错误0。当前报告保留GUI=false；刃甲减伤尚未独立定量验收。
- 正在实现rogue_guard.cpp + Char269/Bullet142，原生2491/2492/2494/2493四模板、静止idleAI、单主人替换、距离与剩余HP限制分担、生命周期/主人死亡换图下线清理。Dark原X1是扩大距离5/6/7/8，X2才是时长9/11/13/15秒，不可误用X1作8s寿命。IronHP继承30/35/40/50%；其他25/30/35/40%，加参考100。参考share基础10/10/20/30，殇影固定20、铁卫/暗魔10；殇影满级低于基础与说明矛盾已记录不擅自发明数值。法术保护10%为明确重建，非权威恢复。
- stage_rogue_guard.py生成rogue-guard-candidate，MDF17757/4548引用/新错0；四NPC用真实WS外观，复用SorcererSummonAI空闲壳且不进入其跟随/攻击/三只计数。deploy_data.ps1固定允许npc.txt/new_ai.txt并纳入输入SHA、备份、回滚。当前尚未部署影卫，禁止先复制数据。
- 全量构建90109因rogue_guard帧时间aggregate收窄失败；已明确expires转换，重新增量构建进行中。GS主对象已ClCompile成功。等构建成功后隔离链接class-skills-rogue-guard-binary-20261130，正常部署并运行probe_rogue_guard.py；探针已写，未运行。仍是刺客阶段，龙枪/战士/道士/法师未进入，不得提前标完成。

### 2026-11-30 00:41：影卫已部署并逐铭文联机核对

- 修正帧时间收窄后50373构建成功，GS入口已ClCompile；隔离链接51451成功。正常部署20460已成功，在线rogue-guard-candidate + class-skills-rogue-guard-binary-20261130，GS13720/Gate15384 READY。npc.txt/new_ai.txt已一起备份和替换，未覆盖其他NPC条目。
- 影卫初测失败两项均为fixture问题：第一个目标2格违反原生MaxGrids1；第二个召唤物使用66号包，旧Tracked仅把65普通怪包写入template，发生KeyError。已纠正1格落点及Tracked66解析，未扩大游戏距离迁就测试。
- rogue-guard-base-live-v3.json自有604/605通过：2491实际66号元数据、主人状态来源精确guardID，HP564/564，实际3201攻击主人-19、影卫564→557；主人与影卫相隔7格后影卫不再损失HP；固定站位、15s到期实体消失、主人状态117清除，业务错误0。
- suite-rogue-guard-003922会话47048：殇影2492、铁卫2494已通过，暗魔2493距离8格仍分担待本会话结束确认。尚未运行新增rogue-guard-cleanup套件（map/logout两项），必须接着验证。主人死亡/影卫被杀尚无独立联机证据，不将源码清理钩子当完成验收。
- stage_rogue_smoke.py已生成rogue-smoke-candidate，MDF17796/4593引用/新错0；仍未部署，需等guard测试结束。保留真实15420..24烟雾实体10s和1/2s间隔，自身15420/友方15422来自独立原生关系扫描；NPC限定躲闪和怪伤加成读现隐藏技能X2/X3；迟滞15426+3步行/跑步帧数，窒息NPC周期伤害；Burst一次根技能伤害20为明确重建。腐蚀铭文未完成，参考陷阱时长10s+每级5s与实际WS表固定10s差异保留，不冒称已全恢复。
- 新探针probe_rogue_smoke.py及suite rogue-smoke已写未跑；先部署再观察真实123实体/状态/敌人无友方增益/减速回滚/爆发唯一伤害。三职业后续和其余六职业任务仍远未结束，当前继续刺客，不得最终交付只剩汇报。

### 2026-11-30 01:00：影卫收尾通过；烟雾/献祭/流血已继续修正；猎命部署中

- suite-rogue-guard-003922三项全部通过（殇影2492、铁卫2494、暗魔2493）；base在guard-base-live-v3.json。suite-rogue-guard-cleanup-004156两项map/logout全部通过，真实观察者确认实体在主人离开后消失。仍无独立主人死亡/影卫被杀/伤害超过剩余HP边界联机证据，源码防护与实测须分开。
- 正常部署98595成功：rogue-smoke-candidate+class-skills-rogue-smoke-binary-20261130，GS15108/Gate8692。新增仅15474魔刃流血按真实攻击快照计算EffectPct；原通用Dot仅用固定值漏掉比例。rogue-blades-bleed-coefficient-live.json自有620/621通过：119周期伤害-10/-20/-30/-40/-50并保持5层，区别旧版仅-4..-20，业务错误0。
- suite-rogue-smoke-004615基础烟雾616/617通过：实际123烟雾15420/160frames，自身15420增益、敌人没有15420/15422。迟滞618/619失败为真实单位错误：Char_A把3当毫秒，经CONVERT_SPEED截为0。按弓手已验证换算改188ms=>3frames，原生成器同步，并在献祭候选追加新节点修15426OnAppend，不改旧MDF字节。
- 正常部署43366成功：当前在线rogue-sacrifice-candidate+class-skills-rogue-sacrifice-binary-20261130，GS22868/Gate23372 READY。Char253新增负param2为最大剩余毫秒的显式选项，已扫描全部在线MDF无旧节点用此形式；非负旧语义不变。噬骨(15454,-5000,-1000)每击+1s、上限5s，不替换Aura/不重注册当前事件。
- suite-rogue-smoke-005208迟滞已通过真实18/19属性增加及到期回滚；Burst失败无真实伤害。定位root1542r4还是非攻击AttackType0，已写4/normalJudge1修正（其他烟雾辅助变体保持0），包含到接下来猎命候选。单独smoke-burst-candidate存在但未部署，不要重复部署它覆盖后续技能。
- suite-rogue-sacrifice-005442四项全部通过：基础628/629真实受伤后命中回血48；吮血、噬骨和延长时长各通过，噬骨632/633三次真实命中续时118剩余4000/3375/2625ms、从未超过5000、原5s后仍有效，停攻后自然到期。首轮005327错误1281来自准备伤害的妖师连续3201间隔1.3s不足，改1.9s并分别记录双方错误后通过，未放宽游戏CD。
- 已实现rogue_hunt.cpp，用现Bullet141 family1548分发前/后伤害阶段，原family0连击行为保持。判定普通/飞镖/暴击/炎龙/火镰/传灾类，只有自己施加的目标标记才增伤和计数；第五击（恶语第四击）按现X3/X4终结并仅清自己标记/计数；还减少真实自身与声明的技能组CD5s（明确重建数量），保留hidden15480..83终结表现通知且关闭递归触发。当前不含铭文额外属性/迅捷等，不能当猎命全铭文完成。
- 猎命stage_rogue_hunt.py生成rogue-hunt-candidate MDF17894/4696引用/新错0；还包含烟雾Burst物理类型修正。初构建16084因rogue_combo.h非自包含缺CCharacter定义失败，已在头中显式include character.h；54738重编成功，隔离链接44911成功。正常部署本轮会话正在运行，先等READY再run_skill_suite smoke-burst和probe_rogue_hunt.py，不可半途结束。
- 最新分支仍codex/ws-sync-105/HEAD1480848c。下一职业仍未开始。主要未完成：猎命实测及追加铭文；烟雾爆发/窒息/友方和怪物躲闪/腐蚀/完整时长；精通额外铭文；暴击/炎龙/火镰附加铭文；冷酷突进/致残/速度；毒药制约反应与心妒/星裂完整；瞬步传灾火径；旋风腿/飞镖完整附加；之后才龙枪→战士→道士→法师，并最终完善文档skill。

### 2026-11-30 01:22：猎命核心与烟雾爆发已通过，追魂镖继续完善实际追击入口

- 猎命正常部署34596成功（GS17592/Gate21116）。suite-rogue-hunt-010147四项base/rune1/rune2/rune3全部通过：实际目标伤害、基础第五击/恶语第四击终结、owner/target状态消费、消费后不重复终结。该套件的hunt-cooldown/hunt-chase只是变体标签，未实际断言冷却量/额外属性或追判速度，不可冒称后者已验收。另新增probe_rogue_hunt_ownership.py，自有双刺客同一目标验所有权，当前运行会话41423，等结果。
- 烟雾爆发还存在本轮生成器错误：写node(0,103)误把global节点103当函数103，后者是打断Aura施法者；global103真实为Char70→Char6。已明确承认并修生成器为扫描70→多弹伤害6→烟雾7；Root物理4/普通判定1同样保留。stage_rogue_smoke_burst.py重生候选MDF17897/新错0，正常部署46417成功，GS11916/Gate13804。rogue-smoke-burst-final-live.json自有646/647通过：真实15424烟雾及恰一次目标-11（还合法命中范围内NPC），错误0。此前005208和010107失败报告保留不是最终状态。
- 已写rogue_dart.cpp，普通1541改真实对象锁定通知，不借用弓箭弹道：实际客户端所有missile行核对无追魂镖条目（此前搜索命中20110是OnCollision31541数字串，非1541弹道）。保留X2系数，补X3固定伤害，4s延迟、6s仅跑速减慢；rune2原15414到期在目标3x3扫一次最多8合法敌人，给15413五秒后减速，15413不递归。延迟自然OnRemove激活、提前驱散不激活，GetRemainFrm无符号到期检测。
- 同1541再次施法兼容路径：已学rune1且命中才有15412/4s，ExtraData0保存精确目标。只在新私有CSpellInstance上设置flag30（已全扫描135个Char138/Bullet64，使用位仅1/2/3/4/5/14/15/16/31，无30）；成本0、瞬时准备、禁止原额外伤害节点，冷却检查和提交仅这个明确phase跳过，原投镖21s及组CD保留，不改请求ID/serial，不改公共模板。BlinkTo合法相邻落点、原PK/地图/生死/距离验证保持。
- 第一版Dart正常部署44108，当前在线rogue-dart-candidate+class-skills-rogue-dart-binary-20261130，GS24260/Gate8440 READY。probe_rogue_dart.py基础648/649证明真实-35、4s标记后15411状态出现，但实际跑速未变。定位Typed MDF paramX4会直接选X4=10，**不计算标签字符串X4*1000/16**，转毫秒的表达式被忽略。已修C++复制Slow ExtraParam把帧数转ms，保持原延迟/伤害快照，base生成器表达式改为X4。需新版再验证实际19属性回滚。
- 核对客户端Index发现1934明确是1541_CQ_KillerDart.rune1.1934_1 / Pursuit。不能只测1541同ID重施兼容就当客户端入口完成。已扩展实际1934无目标请求也解析原命中目标；Parent1541.NextSpell1934非持久学习、1934.SwitchSpell1541按父级rank/rune、CasterCheck必须已学rune1+自有15412，隐藏CanEquip0，不给无标记角色免费位移。base stage_rogue_dart.py和增量stage_rogue_dart_recall.py均同步。
- 1934增量源码起初把坐标变量误写nTargetX，81219编译报错后改为CastSpell实际局部x/y/z；50304与90971构建均成功。stage_rogue_dart_recall候选MDF17904/4713引用/新错0；隔离链接86068成功，路径class-skills-rogue-pursuit-binary-20261130。尚未部署新候选，需先等41423测试结束再正常部署，不可重启打断自己探针。
- probe_rogue_dart.py默认rune1用真实1934并且targetID0，另alias参数验证1541重施；断言真44位移/无重新进场、无二次伤害/耗蓝、消费后原1541仍1306及1934无标记1294。run_skill_suite.py rogue-dart四项已写未在新版跑。接下来须部署并跑完，不在仅构建处结束。后续旋风腿/瞬步火径传灾/额外铭文仍待；另四职业尚未进入，文档skill最后完善未完成。

### 2026-11-30 01:49：追魂四项和猎命所有权通过，旋风腿与精通继续验收

- 保持 codex/ws-sync-105 / HEAD1480848c。rogue-dart-recall-candidate + pursuit binary 正常部署10793通过。suite-rogue-dart-012518四项全部通过：4s延迟和真实跑速回滚；实际1934目标0追击；1541兼容重施；15414只传播一跳。无额外MP/伤害/重进场，原投镖CD保留，重复1934正确1294。
- rogue-hunt-ownership-live-v2.json（11227）自有663/664/665通过：两刺客同一目标15438按caster并存；A第4击-125仅消费A，B自己的15404计数仍产生，B真实-30，错误0。首版单击无伤失败保留，第二版同步交错命中和完整诊断通过，不修改仇恨或命中规则。
- 新 class_skill_monsters.cpp + Bullet143 读取独立class_skill_monsters.txt。参考C#怪物实例.怪物种族实际来自模板怪物分类，不是原生SpeciesType，更不是JSON的怪物种族字段。最初生成器误读字段得到全0，已修正为精确怪物编号→怪物分类；1620精确匹配：普通1479/不死70/祖玛33/猪38，参考表本身无虫族2/沃玛3/魔龙6显式分类，记录缺口，不按名字猜。初版全0数据已被最新候选替换。
- 旋风腿rogue-kick-candidate正常部署15444成功，二进制class-skills-rogue-kick-binary-20261130。替换16938旧0.8武器系数+400cm击退链为原X1固定伤害、等级1/2/3/4格/每格3frames；rune2真IgnoreDefense及精确祖玛/魔龙附加X2；rune3按X2自然概率/X3时长玩家仅步行/普通NPC49160麻痹，排除quality>=6。StarBurst15336真IgnoreDefense列补正。Precision rune3真实OnKillNpc/Player钩子只为虫/猪野怪回血X2，不对玩家/宠物。
- 旋风腿尚未完整验收：rogue-kick-debug.json668/669基础通过真实-8与4格49位移；suite014050/014218首次负伤断言遇正常防御减至0，报告实际97和49；014317遇原生碰撞导致0步49，工具增加可见占格走廊选择/诊断，不改游戏碰撞；014626测试角色创建未完成，未进入技能。后续仍须四变体联机通过，禁止标全完成。
- 又发现精通rune4/5的原X2=3000/2000是概率，被首组通用flat链误当固定伤害。新增stage_rogue_precision.py替换为准确+真实event10自然概率；15341十秒5层→15342(6s+rank秒)，15344表现；rune5→15345；实际1933当前父级rune只消费对应ready一次，rune4五段400/600/850/1100/1350ms，rune5两段400/600ms。移除概率当固定伤害，真NextSpell非持久学习。rune4每段使用WSX3系数，未照搬C#递增系数，明确重建边界。
- 精通审判印在_OnRollPhy仅普通野怪跳过闪避（玩家/精英Boss/召唤物保持）；暴击鹰眼按普通怪X3/精英BossX4，狩猎按沃玛/祖玛X3概率，传入真实受击目标。新C++构建26462成功，隔离链接16782成功。Precision候选MDF17952/4762引用/新错0，正常部署11902已READY：GS21348/Gate10780。当前在线rogue-precision-candidate + class-skills-rogue-precision-binary-20261130。
- 正在跑run_skill_suite rogue-precision，会话23198（shadow/flash/kill-heal），必须先读结果再改部署。新增probe_rogue_kill_heal.py使用真实1032猪与实际攻击/死亡/HP，GM仅准备和失败清理；probe_rogue_precision.py自然概率、层数、真实1933段数、未持标记1294和一次消费。所有GUI仍false。
- 刺客尚余多项特殊铭文/冷酷突进致残速度/鬼灵传灾火径/毒药制约心妒/完整烟雾等；龙枪→战士→道士→法师仍未开始。文档和skill最终完善待全任务，不能以这次构建或部分通过当任务结束。

### 2026-11-30 01:58：精通五段尾段修正；旋风腿前三项通过

- Precision初验015149失败原因是无铭文1534未NextSpell1933，切铭文后返回1284未学会，非“接受无标记”。已补所有1534变体NextSpell1933，父级SwitchSpell/ownedCasterCheck仍限制实际使用。增量stage_rogue_precision_learning.py，部署18958READY，GS15920/Gate23268。
- suite-rogue-precision-015129自有679/680证明自然15341层数118=2/3/4/5，15342真实9s生成；但1933只有三段，未通过。定位HardTimeAffectedByCharLevel1把1450ms尾摇按等级缩短，1100/1350ms后两段丢失；候选设0。TryExCastTrigger仅1933r4私有实例用参考五段系数（rank3：5000/6000/7000/8000/22000），第2段起忽防；r5第2段用原X4，保留原X3fixed。前报每段相同系数的重建方案已被这一最终源码取代。初次编译误用m_ExParam，改GetExParam()->后32810构建通过；5583隔离链接完成，目录class-skills-rogue-precision-phases-binary-20261130，尚未部署。
- suite-rogue-kick-015450（19248）基础、周围r1、龙摆r2三项已通过。rune3仍在运行；发现新生成器误用Bullet6（向caster加Aura）而非4（target）。已修base generator及增量六节点（17952→17958），保持原MDF字节不改，目标玩家15331/普通NPC49160；探针新增不允许caster被控断言。等19248结束后才能正常部署最新增量数据+phases binary，再跑precision和kick-binding。
- 角色创建偶发未完成，probe_skills.Tracked构造失败现在只记录creation/error包108/1003/1004/1005及错误，不包含票据或凭证，避免把未进入技能测试误判游戏效果失败。
- 最新增量candidate校验17958/4767引用/新错0，输入SHA基于在线learning版本。probes和binary均无GUI证据。其他剩余职业及技能清单同上，继续推进，不结束在汇报阶段。

### 2026-11-30 02:26：精通/冷酷核心补全通过，铭文确认与GM第5铭文已修

- Precision五段最终部署85031成功，GS19288/Gate7488。suite-rogue-precision-015921 shadow691/692通过自然层数与五段，flash693/694共90真命中无mark失败。诊断最终定位测试GM gs_gm/main.lua:EquipRune把rune>4静默echo拒绝，实际还是无铭文；不是概率太低。修为0..255且必须FindSpellTemplate真实存在，不乱发技能。GM脚本已正常保存重启59501加载。
- 闪击有限日志precision_flash已确认真实rune5 chance2000，在后续待部署源码中已移除临时日志。准确数值不是靠改概率迁就测试。
- 新rogue_cold.cpp、Char268 family1538，Prepare1930仅自有15380+15382把独立实例范围扩到3格；OnCast原生Dash逐格检查并发49，15382一次消费，15386表现；r2自有15381下次1930命中保证目标15331按ColdX1=4000ms，消费pending。r3保留实际15381状态做3s短加速，X2独立快照为-188ms=3frames，仅角色真实正伤害续1s，上限3s剩余，到期不复活；数值为明确重建，未声称官方。r2同一15381快照X2=0无速度，回滚使用各自快照。
- 最初Cold候选18025用了C226条件→Char_A回滚属性，被GS7256原生_CheckConditionNode拒绝启动，无玩家进入。deploy85566正常回滚停服没等到其他核心退出，未强杀。recover_failed_start.ps1核对data-backup-20261130-020719与上次READY清单所有SHA，确认GS已退出后恢复五配置+phases EXE，正常补起GS17156 READY（5582）。修为独立参数直接速度链后18024/4821引用/新错0；94752构建成功，97878隔离链接成功；9843正常部署READY GS13864/Gate9212。恢复不是崩溃修复，不冒称图形验收。
- validate_candidate.py新增原生条件分支及其next子树禁止Rollback函数。按真实分发表数组序号读TRUE，不能按ModifierChar_A函数名当数字；旧18025两条非法节点曾被增强校验成功拒绝，新18024通过。
- 另发现原生G2C_EQUIP_RUNE100在Gate没有映射。参考C#角色装配铭文是WS101/6字节：ushortSkill@2/rune@4/rank@5；已补ws_ui_protocol.cpp按实际布局，仅明确100→101。test_ws_protocol489项及test_ws_ui_protocol均通过；Gate只ClCompile后56876隔离链接class-skills-rune-ack-gate-binary-20261130，25759正常部署READY。在线GS20612（cold-snapshot）/Gate23948（rune-ack），当前配置18024。GM脚本修改在仓库运行junction，未改变游戏职业平衡。
- probe_skills.gm对equiprune必须收到真实WS101的相同skill/rune/level，不再依赖被丢弃的GM聊天echo。开始曾误用echo中文/ASCII断言失败，已替换，不拿那两次未进入技能测试当效果证据。
- suite-rogue-precision-022114（73239）两项通过：flash自有702/703，正常概率生成15345，真实1933rune5两次伤害、consume/repeat1294；kill-heal真实1032猪击杀，已受伤主人按现rank3X2回血10，错误0。shadow在015921通过。精通审判额外嗜杀/统计必中特性仍需补，不能把所有精通铭文都标全验收。
- suite-rogue-cold-022243基础、灵光突进、致残三项通过；speed因探针把118实例偏移误写6而非8出现空updates，实际状态已续时。probe修正owner@2/instance@8/remaining@17后suite-rogue-cold-022504 speed全部通过，真实速度增益、延长、<=3000ms、停止后到期属性回滚。四变体均通过，GUI=false。
- 旋风腿suite-rogue-kick-015450前三项通过；缚魂状态目标已改Bullet4并在85031部署，但补验020548因角色创建未完成而没进入技能，仍需再跑 --from kick-binding。
- Documentation/skills新增references/class-skills.md并路由SKILL.md，安装C:/Users/Administrator/.codex/skills同步两文件（备份入口installed-skill-before-class-skills.md）。官方quick_validate最初缺PyYAML，隔离pip缓存安装到audit/skill-validation-deps后两份均Skill is valid。未改系统Python环境。最终全职业收尾仍需补充最终证据。
- 当前新增未部署源码：rogue_kill::OnLethalDamage仅真实CBullet正HP→死亡调用，暴击r1正常/暴击杀野怪触发实际15311/15312血爆；火镰r1真实1932击杀普通怪按X3概率刷新Cold，玩家必刷新Cold/Blink/Stealth，X4事件CD和真实技能组保留。尚无配套候选/测试，不计完成。初构建AddCooldown临时值不适配INT32&，改interval变量后22045构建通过。后续需配置15311/12实际X3伤害/尸体范围，背刺、精通审判嗜杀、炎龙灼烧及其他额外效果，再链接部署验证；不得先复制未配套binary。
- 当前无活动探针（13222 speed已结束0），可直接补跑kick-binding或生成后续候选。保持六职业顺序，龙枪/战士/道士/法师仍未开始。当前用户离开休息全权接管，继续工作，不停在进度汇报。

### 2026-11-30 03:09：刺客血爆、炎龙、火镰、背刺与灼烧药品实测

- 分支codex/ws-sync-105 / HEAD1480848c未变。combo-extras二进制正常部署21782后，dragon/burn两项suite-rogue-combo-extras-023509通过；修正Char7只创建一个场实体、19321为真实15390方向3x5范围/IgnoreDefense后，正常部署52807，suite023956 fire通过真实周期伤害及到期停止。既有实际WS系数保留，与C#数值差异列为重建边界。
- 火镰杀人刷新用两个自有59级角色，真实攻击预伤而非GM改血/强制死亡。suite-rogue-combo-extras-024906 kill-refresh通过：实际1932杀人刷新Cold/Blink/Stealth，12秒事件CD内第二次真击杀不刷新，1306为预期拒绝；9473是成功通知，单列而非忽略全部错误。未修改新手PK保护。
- suite-rogue-npc-extras-025042两项血爆通过：真实1530/1930击杀自有5263小体型怪，实际15311/15312子技能打中邻怪，暴击血爆忽防。原5218大体型/游走造成范围不满足，工具改合适小体型、观察真实占位与命中，不改碰撞规则。
- suite-rogue-npc-extras-025327审判通过：普通951高敏怪，真实30次普攻命中，准确15对敏捷20，出现自然15340及额外伤害。原3110蝙蝠未出伤害包，不是有效命中测试；未调整概率或战斗规则。
- 背刺补实际15311/1500ms残影，数据候选18062正常部署88153 READY；GS19380/Gate8492，GS为rogue-combo-extras binary、Gate为rune-ack binary。suite-rogue-backstab-025854 front/behind两项通过：正常WS16转向及WS50权威朝向，真正1930伤害后仅背后触发残影。
- rogue-burn-potion-live-v2.json通过，自有747/748真实普攻受伤、实际使用301小红药：普通恢复20，灼烧掉血22补偿后恢复10，错误0。首版准备两瓶后第二瓶在探针库存中缺失，未当效果失败；第二版各次只准备一瓶并实际使用，未改游戏物品逻辑。Hunting药品增益尚未独立验收。
- 核对参考Buff15300星裂涂层本身也是1800000ms，WS描述说缩短但参考无缩短数值，暂保留参考，不按旧待办猜改。其他Poison铭文/鬼灵步火径等仍待，龙枪/战士/道士/法师尚未开始。
- 新写rogue_poison.cpp+h，真实15336命中标记期间已接受的六种指定技能触发15337六秒walk-only；15337期间六ID在消耗前拒绝，其余技能保持。明确ID2046/1536/1202/1035/3018/2532来自WS说明。来源已离场则不重标为自己，原生AppendAura要求存在source这一边界仍保留。候选18063/4851引用/新错0；首次构建缺include/GetExtraParam误名已修，89835构建成功。隔离链接96034正在进行，尚未部署，不计已验证。probe_rogue_constraint.py已写，接下来正常部署并实际验证。
- 所有本轮证据gui_verified=false；最终文档/skill仍需随全职业完成更新，不可把此记录当任务完成。

### 2026-11-30 03:17：制约印通过，传灾落点通过，火径去重修正待复验

- rogue-constraint-candidate18063正常部署37262 READY，GS22764/Gate20436。新增模块rogue_poison.cpp，CastSpell在消耗/实例分配前只拒绝15337期间明确六ID；成功接受这些技能时，真实15336且原施法者仍存在才附加其所有的15337/6000ms。native Char71只步行而非全技能眩晕。首测过早重复Kick得到原有1281忙碌；等1.7s原技能后摇后，rogue-constraint-live-v2自有751/752通过自然标记、真实Kick触发、1293选择性拒绝、Cold可正常用、到期解除。未放宽忙碌/冷却检查。
- 新rogue_blink.cpp及Char266成功BlinkTo后调用Arrived；rune1实际15370到达范围伤害；rune4实际15371 owner aura按WSX1=6000ms，250ms只在GetMoveState非STAND时检查走过格，触发15372→实际15370场实体/6s/每秒15371真伤，X3flat5/6/7/8沿WS保留（C#3/6/9/12不同），owner+scene+grid去重并在角色UnInit遗忘。角色原生格坐标单位用GRID_WIDTH，不猜客户端单位。
- stage_rogue_blink_extras候选18068/4852引用/新错0，构建96496成功，隔离链接79441成功，正常部署27810 READY GS11108/Gate9452。首版测试x+64位置未位移（无错误，落点合法性未满足），选择既有明确可用-y走廊；rogue-blink-calamity-live-v2自有755/756通过真实44到达+15370对附近敌人-9，无错误。
- rogue-blink-fire-live-v2自有757/758真实生成场，但同格重复3次失败。已定位新模块Child错误把CastInstantSpell返回0当成功，实际error_def.h errSuccess=1，所以未登记成功场。现已改为==errSuccess，14945重建正在运行。当前在线仍第一版，必须链接新binary并正常部署复验，不能声称去重已上线。
- 新probe_rogue_blink_extras.py实际C2G17移动、静止不产火、重复格唯一、六秒实体寿命、敌人站火格真实伤害和到期停止；Calamity击杀后刷新窗口尚未实现，当前仅落点伤害通过。剩余Poison/Hunt/Smoke特殊铭文等边界同上，后四职业未开始。GUI始终false。

### 2026-11-30 03:28：火径、猎命死亡、狩猎药品通过；腐蚀实现候选

- 火径errSuccess修正14945构建成功，8052仅隔离链接未部署；随后猎命死亡清理模块加入并74131构建成功，15506隔离链接完成。部署工具拒绝空配置候选（未停服）；补同SHA在线aura.txt快照配对binary后，22803正常保存部署READY，GS18072/Gate23972，binary为class-skills-rogue-hunt-cleanup-binary-20261130。
- rogue-blink-fire-live-v3自有761/762通过：静止不产火，三处实际15370火格各唯一、96frames，真实15371三次-8，owner aura六秒自然移除，场到期后无再伤害，错误0。先前v2同格重复失败已被该最终版本替代。
- 猎命TargetDied在CCharacter::Die原生_ClearAfterDie前，收集各施法者target marks后再分别移除其owner状态/计数及target marks/steps，避免边遍历边删。rogue-hunt-death-live自有763/764通过：不同攻击者真实1932(-43)+1530(-19)击杀自有5263，宣告owner与目标mark均立即真实117清理，未用GM死亡，错误0。
- rogue-hunting-potions-live-v2自有765/766通过：自然1930触发15312十秒；同种301普通恢复20，Hunting实际恢复31；实际401蓝药恢复46（30/45再加自然1点恢复容差）。真实其他技能先耗蓝至146/221，未GM改血/蓝。首版探针错按79双int读取（实际只有当前MP单int），且Dart后摇等不够返回1281；已修79+属性17最大MP和2.1s间隔，无游戏概率/后摇放宽，最终错误0。
- 新rogue_smoke.cpp/h在真实hit事件之后、原生防御之前，只对NPC且施法者当前已学1542rune2、目标持该施法者自有15425腐蚀标记时设置私有bullet IgnoreDefense，不改共享spell、不让他人获得忽防、不作用玩家。stage_rogue_corrosion补实际15425扫描/标记，真实15422云保留原owner/ally效果并增加NPC扫描。2500ms状态跨原生2s周期；参考1500ms差异明确，离开云不再刷新后自然消失。
- Corrosion候选18073/4856引用/新错0；76016 gameworld构建成功；class-skills-rogue-corrosion-binary-20261130隔离链接正在进行，尚未部署/验收。下一步先读链接结果再正常部署，并完成窒息真实周期伤害、腐蚀真实防御对照。
- 刺客尚余心妒召唤加伤、星裂涂层时长参考冲突、传灾击杀刷新窗口、猎命额外属性/加速及部分边界量化；后四职业尚未开始。所有GUI=false。最新文档插入03:21段落、skill参考补Char7单实体和errSuccess=1经验，安装skill尚未同步本次增量。

### 2026-11-30 03:38：心妒与传灾刷新通过，猎命附加属性进入部署

- Corrosion68768正常部署READY，GS16728/Gate16420。rogue-smoke-suffocation-live自有767通过高防2191怪真实9次15422子技能-20；原子技能缺忽防可被防御抵消已补。rogue-smoke-corrosion-live自有768同角色/同2191/同普通烟雾加成对照：五次基云15，腐蚀26/27，真实自有15425标记，错误0。仅用GM invincible保护自有施法者承受怪攻击，不改其输出/怪物防御/命中。目标NPCpattern2521防御20，实际source是npc.Pattern到npc_pattern.PatternID，不用npc模板号误索引pattern。
- 心妒rogue_poison::AfterDefense仅host非0的NPC召唤物、自己15334涂层、当前1533rune2且目标有自己的15331/15304时，原生X3加伤一次；固定量解释为重建，WS只说提高伤害没给单位。55875构建成功，86710仅旧Heart隔离链接未部署；随后合并传灾3s窗口47822构建成功，16420新隔离链接，51547正常部署READY，GS11280/Gate20260。
- 传灾在成功瞬步到达时设置独立event1537的3秒击杀窗口；X1原本17500是伤害系数，不拿它当时长。3秒为明确重建值，参考无窗口数字。OnKill真实同场景敌人击杀只在窗口内刷新1537本体与真实组CD，不能延长事件窗口，兼容自然归属到主人的击杀。
- 27995三项全部通过：rogue-heart-summon-live自有769/770真实2492影卫，未涂毒正常-11/-12，自然15%毒触发后真正-21（+10）、实际15331/15304、错误0；rogue-calamity-kill-live771真实落点伤害-19加1932击杀-43后第二次实际Blink允许，首次CD拒绝1306保留；late-kill772等超过3s后真实击杀，仍1306，未误刷新。
- 猎命额外属性/移速已实现候选：Owner声明只在独立Aura快照X1=rank+1给rune1刺术上下限、rune2准确、rune3敏捷，全部inscribed移速加1frame。明确为保守重建数值，参考Buff无量；原生rune2rank3实际CD20s对比base30s保留。OnAttack仍从Learned原始X参数读伤害，不被Aura的stat参数覆盖。追判自有标记有效命中给额外1frame/1s，终结改2frames/3s，长3秒对应实际WSX6=3000；速度幅度/短1秒重建。49162/63仅服务端记账，无借用客户端图标，实际77同步。
- stage_rogue_hunt_stats候选18127/4906引用/新错0；初构建漏include rogue_hunt.h已补，31014构建成功，43979隔离链接成功。47854正常部署进行中，尚未标通过。probe_rogue_hunt.py加强实际属性加4与速度/终结回滚、短长追判速度、rune2真实16.5s重施CD验收；接下来跑四变体及必要所有权回归。无活动探针可安全重启。
- 其他四职业未开始；Star涂层时长参考冲突仍保留30min，GUI=false。skill安装增量同步和最终runbook待全任务收尾。

### 2026-11-30 03:57：猎命四变体与收尾补验通过，遗漏技能入口已补

- 47854正常部署READY GS22900/Gate13324，hunt-stats binary。suite-rogue-hunt-033810四项全部通过：原基础/4击/5击终结链保留；铭文实际刺术/准确/敏捷加4、移速加1frame、终结后回滚；追判真实49162/1s与49163/3s及额外移速变化/到期回滚；rune2真实16.5s再次施法证明20s本体减5s与实际groupCD保留。34746末项rogue-hunt-ownership-stats-live自有791/792/793通过双caster并存和分别消费，A第4击-90只清A，B自己的计数与真实-38保留，错误0。
- 星裂rogue-star-poison-live-v2自有782通过高防20的2191，自然15%触发真实15336爆发-4，普通15304持续掉血和状态均不存在。首版把0.35乘11/12整数计算硬写成4而实际可为3，修探针用属性12/13推导3..4，不改伤害或概率。涂层本身30min参考冲突继续保留。
- 刃甲rogue-blade-armor-live-v4自有789/790通过：真实入伤28/29/27，对照有15472时25/27/26，平均下降且8秒状态到期，错误0。此前探针漏过滤妖师32010/32011真实伤害子技能，一直只计3201主技能；不是已确认距离导致。第三版4次攻击有一次自然未造成负伤，只得3个有效样本，修为至少3个真实负伤样本并按实际数量算平均，未改命中规则。
- 复查原职业清单发现1540初级冷酷OnCast0，1549初级追魂镖旧位置型通知/无延迟效果，1543漫天花雨、1544残夜断肠、1732强化潜行、1733强化毒药此前未完整审核；因此仍不标刺客整职业完成。1543/1544原生ExCast时间相对Cast起点，已有prepare加hard窗口，不能仅拿ExCast大于hard就认定必丢段；保留实际WS伤害X1与时序待实测。
- 新stage_rogue_secondary候选18148/4926引用/新错0：1540仅未附铭文9/12s的15380+15383及已学连招ready，清高级rune状态，保留书籍获取和CD；1549真对象锁定/5格/原X2系数加X4固定伤害、4s延迟/6s仅跑速，负X3(-5000)按目标跑速50%快照为帧后沿用主技能ms转换，不能追击；1949旧入口不开放装备。1544补真实15440/41五秒FX，1543保留现有范围伤害图做真实验收。
- 新rogue_strengthen模块：实际已学1732作为被动，在1532正常施法图之前给17320保证1s隐身，原X1自然概率清20440..43并给17321/3s抵抗X2；已学1733对自有致残/毒状态目标触发17330/31/32，分别10/5/1秒，caster事件CD5s，X1按RATE_MAX伤害百分比（rank3=3%）、X2按药品百分比（rank3减30%）明确重建。DrugRecovery仅实际慢药受17330减疗；不改即时药/自然恢复。参考C#没有这两个技能文件，只能按实际WS说明和参数绑定，未声称官方数值恢复。
- 核对参考C#数据类技能数据：被动技能为自动装配；当前原生最多3个passive槽、WS大BindSlot位不是直接可复制槽位。没有修改槽位schema、没有扩展DB/消息数组、没有开放觉醒页签或真实玩家资格。增强通过已学被动影响父技能，避免伪造主动1732/1733按钮。
- FirePath注册表改为与rogue_guard一致的进程生命周期存储，Role析构Forget不会遇跨TU静态先销毁；16393构建成功。75471最新gameworld已包含BasicDart/registry/strengthen，75543隔离链接成功。55188正常部署secondary进行中，必须读READY后跑rogue-secondary五入口、rogue-strengthen两项。无其他活动探针。新增probe_rogue_secondary.py已就绪，strengthen探针尚待写。
- 已同步class-skills参考到安装skill，仓库和安装官方quick_validate均有效；本轮加Char7、errSuccess=1、WS101/79/118偏移、Pattern关联、药品和同增益伤害对照经验。runbook也已补逐职业流程。后四职业仍未开始，所有GUI=false。

### 2026-11-30 04:04：初级与觉醒四入口通过，强化被动继续复验

- secondary55188正常部署READY GS21336/Gate11032。suite-rogue-secondary-035733：basic-cold30.5s、basic-dart35.9s、rain-of-flowers11.4s、night-end11.4s均通过：初级冷酷不继承已装备高级rune3速度，真实1930/31/32完整命中和消费；初级镖真实伤害、4s后跑速12到18且走速不变、6s后回滚/不赋追击；花雨/残夜实际两NPC各恰一次范围伤害，残夜实际15440/41FX，两者后置ping仍在线。技能书/觉醒仅准备自有测试角色，没有开放真实资格。
- 额外尝试night-end-variant在GM装备1544rune1时缺真实101被严格拒绝。已确认spell_var只有1544rune0level0，C#也仅有1544-0；原spell表rune1行没有实际变量所以没有可用模板，不是一个真实玩家可用铭文。未补造变量/强开；正测套件移除这个遗留候选，原失败记录保留，不能当游戏技能命中失败。
- 强化潜行初测suite-rogue-strengthen-035928自有801/802：真实敌方20440、增强17321/3s及普通15320出现，但17320保证隐身被旧_CheckAuraAppend的所有隐身战术标记阻止，发1538。57052构建修复：仅实际已学1732角色的17320一秒状态可与TacticalMark共存，新mark也不移除此一秒状态；其他隐身拒绝/移除逻辑保留。不以放宽所有标记检查处理。
- rogue-guaranteed-stealth-candidate配同SHA在线aura快照，69091隔离链接成功，47714正常部署READY，当前GS22344/Gate14788，binary class-skills-rogue-guaranteed-stealth-binary-20261130，数据保持secondary18148。原Gate仍rune-ack版本。
- 强化毒单测suite-rogue-strengthen-040138未进入战斗，因为多余地要求不参与攻击的Warrior目标装备不存在的99900002包裹项；移除无关装备前提，未改目标防御/命中。probe_rogue_strengthen.py两项已写：真实ArcherMark解除/17320一秒/17321抵抗1500三秒与回滚；正常受伤/真实小红药20对比增强后的14左右、自然毒触发17330/5s事件CD/10s到期。当前51194正在复跑两项，先读其结果，禁止重启中断。
- 未改WS被动栏映射、qssSlotCount、DB或消息数组；先前探索大BindSlot时已核对参考技能数据的被动自动装配，最终使用已学被动作用父技能，没有扩槽方案落地。BasicDart负X3按50%跑速时长增量是明确重建，参考15411固定8帧与WS参数不同，仍不冒称官方还原。
- 下一步完成强化两项及相关必要回归，生成刺客分项清单后按顺序进入龙枪。其他四职业未开始，全部GUI=false；最新版WS_CURRENT_PROGRESS已插04:03段落。

### 2026-11-30 04:30：刺客强化收尾通过，龙枪第一组进入部署

- 分支codex/ws-sync-105 / HEAD1480848c未变。suite-rogue-strengthen-040347强化潜行/毒药通过：自有805/806真实20440清除、17320保证1秒、17321抵抗1500三秒及回滚；807/808真实慢药20→14、自然触发与到期。suite-rogue-strengthen-040623/enhanced-poison-cooldown通过自然毒与两次实际攻击不刷新、5秒后允许再触发。ROGUE.md已整理22技能和明确边界，GUI=false。
- 龙枪基线spear-active-baseline、spear-switch-baseline完成诊断。1203/1208/1210真实请求为WS33，原WS34的1286不能当切换技能坏；初始准确仅7，中级枪法OnEquip为空。1202参考为无伤害、仅低等级目标的推退；1204旧图缺X1固定伤害。参考lua/Buff/buff.lua另承载斗气与燃血、龙驹退出效果，后续不能漏审。
- 新spear_skills模块实现实际已学被动准确/普通怪必杀、钩镰自然撕裂/自身所有权与五层上限、真实非普攻技能击杀回血、斗气互斥模式及1206→1606真实子技能。数值重建与剩余行为详候选manifest。stage_spear_foundation首运行读到表内Both元行失败，已仅处理数字ID；未部署失败产物。重建gameworld成功；隔离链接62041成功。
- spear-foundation-candidate静态18208节点/4994引用/新错0，保留法师2555两项原有警告。38089正在正常保存部署；未计联机通过。新增probe_spear_foundation准备实际准确、斗气加成/回滚和钩镰伤害断言。龙枪其余切换、护甲/召唤骑乘、燃血、觉醒、强化及后三职业仍待。保留全部既有工作，未切分支、未提交。

### 2026-11-30 04:34：龙枪第一组真实通过，第二组开关链部署中

- foundation38089正常部署READY，GS10932/Gate12668。spear-modes-base-live自有812通过：准确15（旧基线7），狂龙最大物攻17→21，等待正常30s后1606真实子技能切为游龙防御2/3/4/5各+4、攻击回滚17，12060真实移除，错误0。
- spear-tear-live自有813/951怪通过：铭文1真实普攻触发12050，真实119持续伤害-2/-4/-6/-8/-10，五层上限及5秒自然到期，错误0；无直接改血、强制触发或放宽命中。高防20的2191不适合普通17攻击，此处用防御0的951而不改游戏防御。
- spear-push-live自有816/817通过：1202零伤害、目标真实16656→16528四格推退。spear-thrust-clear-live自有818/819通过：目标离开路径后真实16688→16560四格。首thrust-live相邻敌人在路径上，移动被正常占位阻挡但实际-47，原测试错误期待穿人；核对C#能否位移确认数量0会阻挡，已分为清路位移/阻挡伤害两项，不改碰撞。六格首测仅临时角色创建未完成，服务状态仍READY，非技能效果失败，待正常补跑。
- 新spear-switches-candidate18277节点/5032引用/新错0；实际WS33切换真实12030/12080/12100/12101标记，关联已学NextSpell子技能，以1200按自身准备标记替换攻击，父铭文私有选择，实际伤害flat/coef绑定，凌云仅合法邻格落点BlinkTo。81429构建通过、3653隔离链接通过，42908正常保存部署正在启动，不计联机已通过。
- 新probe_spear_switches及spear-foundation补验套件；龙枪其他铭文/护甲/燃血/龙驹/军魂/觉醒与后三职业仍待。所有GUI=false，六职业任务未完成。

### 2026-11-30 11:00：D盘恢复，继续龙枪护甲与招架

- 用户确认D盘恢复，核对仓库/dirty仍为原分支codex/ws-sync-105 /1480848c，未切分支。磁盘中断后旧GS16884/Gate24952/MySQL已退出，原生命周期start正常恢复READY：GS18668/Gate17592/MySQL17092/Account23404，未强杀或改盘符。此前suite-spear-switches-043434报告均完整通过：横扫26s、枪出27.8s、凌云31.5s，真实普攻替换/两段/状态消费/切换关闭/合法落点追击和ping存活。
- 中断时尝试的晶甲补丁确实未落盘，本轮重新实现：1209按WSX2基础盾加参考0.5物攻的独立X4快照，rune2攻击增量翻倍为明确重建；native24/25真实吸收与耗尽，WS6/9s，野怪伤害按X3减40/65%。1213近战物理/刺术1格内实际剩余60/40%伤害，r2成功招架回血45，r3魔躲+2000，均读Aura快照并到期回滚，不影响远程魔法。原始技能消耗/CD保留。未验证多盾并存边界。
- spear-protection候选18294节点/5049引用/新错0；15945构建通过，隔离链接已启动，尚未部署。probe_spear_protection新增真实受伤、实际盾吸收/到期后重新受伤及魔躲回滚。
- suite-spear-foundation-105925补验正在执行，首项fury-scale已通过，继续后不可重启中断。龙枪后续护盾/招架实测、其余技能铭文以及战士→道士→法师仍待；所有GUI=false。

### 2026-11-30 11:08：晶甲与魔躲、六格和阻挡伤害通过，龙驹准备部署

- protection71294正常部署READY GS18060/Gate20276。suite-spear-protection-110434四项全部通过：crystal-shield41.7s真实对照受伤、两次攻击被实际盾吸收为0、6s到期后正常重新受伤；parry-dodge34.1s实际12133魔躲+2000和8s回滚；thrust-six54.8s训练场真实六格；thrust-blocked-hit28.8s相邻角色占位阻挡但真实1204伤害。均自有账号，未启无敌验收防御。
- suite-spear-foundation-105925龙鳞/龙威两项通过（45.9s/37.8s），原公共地图六格两次遇路径占位，后训练场逐格合法性和附近actor检查后通过。保留失败报告，不调整移动碰撞。
- 龙驹真实参考为12120/21/22骑乘Aura，客户端Index CQ_Skill_Spear_1.*Horse*，不生成假马NPC。新实现10s/3frames速度、成功施法退出、自然到期退出、10s追击/2frames和5s各铭文后接效果，提前剩余>5s下马减本体CD5s。破军nativeX2=25物攻、救主-X2=1400减伤快照；速度单位按参考frames明确重建，不把nativeX3=-800直接当ms。只指定玩家25340/20472/73/74免伤，bullet与DoT均接入；龙卫1126未强开。
- 龙驹18316节点/5071引用/新错0，97515最终构建通过；隔离链接已启动，尚未部署。probe_spear_steed已准备真实持续时间、速度/退出/属性回滚和提前退出36s真实再施法。仍有龙枪其他技能/铭文与后三职业待，GUI=false。

### 2026-11-30 11:21：军魂8/12次与龙驹自然退出通过，组冷却修正

- Army45616正常部署READY GS15180/Gate22348，数据18333节点。suite-spear-army-steed-111438：army-base36.8s、army-extended46.4s通过真实12140/12141对子目标攻击恰8/12次，次数耗尽实际移除、后续普攻不再触发，后置ping正常；steed-natural25.7s通过10s骑乘与10s真实后接追击/速度回滚。初版自然到期缺TrigOnRemoveWhenTimeup已修，保留原失败报告。
- steed-early-cooldown40.7s失败为真实1306，定位1212尚有原生group7-40000，本体减5s仍被组阻挡。新源码同步减少实际关联组5s，并给GetRemainFrm返回unsigned做上界检查，避免自然到期负帧回绕误触发早退减CD。当前在线尚未该修正，待support候选一起部署，不能计早退通过。
- 新实现1207按斗气给自身/盟友Holy或MaxPhyDef，参考基础3/5/7/10和15+rank秒；铭文1自我增强120按120%明确重建，铭文2仅普通野怪眩晕3秒。新1218原生目标锁定/真正flat与coef/游龙怪物系数/远近3和6格重建/狂龙减速快照、重复龙啸2s保护、定坤（当前WSrune2）三秒后逐层属性衰减。1216/17原BeforeEffect0已补实际WSX1系数；客户端无12160/12170Aura，未生成假FX（首生成KeyError未部署，已移除假设）。
- support18357节点/5111引用/新错0；编译曾枚举名satTargetObjectType错，已按原生satTargetObjType改正；49385最终gameworld成功，隔离链接正在执行。接下来完成support配套真实验收、重跑龙驹早退与剩余铭文，再继续龙枪燃血/强化/其他铭文及后三职业。

### 2026-11-30 11:31：龙驹全变体通过；圣伤语义核对与燃血候选

- support67506正常部署READY GS13304/Gate17048。suite-spear-support-steed-112400前3项全部通过：early-cooldown41s真实36秒可再骑乘（本体和组7均减5秒）；break-army17.7s实际25物攻/5秒和额外速度、10秒追击后回滚；rescue43.7s实际1400抗伤/5秒和追击回滚。先前自然退出25.7s也通过。早退原组阻挡1306保留失败报告，现最终重跑已通过。
- realm-fury原测试读取WS属性32得0，确认Gate有意排除native32，因为WS32不是Holy。进一步追C#游戏对象属性：最小/最大圣伤67/68，技能实际随机Holy加伤适用于普通目标，且多目标时除4；nativecatHolyDmg32为固定不死系伤害。已在私有伤害结算把12070/12181两Aura贡献改为随机0..最大Holy/普通目标也生效，从原不死项仅减掉这些Aura贡献避免双算，原武器不死系Holy保持。未直接映射错误属性ID。probe改真实普通2191怪/防20的伤害对照和到期，Roar衰减读真实共享MaxPhyDef3，不把不存在的WS32当游戏效果缺失。
- 新1211燃血实际累计丢失HP（含真实自身DoT）/受击次数计数，原生X1=100/降门槛50、X2=60次、X3=8.063/延长15.063秒保留；伤害单位和次数单位按WS描述明确重建，未擅自降低60次。参考3%/层最多5层，实际增伤/抗伤用EffectValue300+Char4 AddA，不能Char3 AddB乘零。计数存在自有AuraExtraData，不用跨角色全局计数。狂龙/游龙清不相符状态、rune3同时两计数，原生剩余passive2自动装配，无扩槽。
- blood候选18365/5122引用/新错0；62322最终构建通过，隔离链接正在运行，尚未部署。probe_spear_blood准备实际累计伤害门槛、六只自有普通怪真实60次受伤、效果到期和属性回滚。仍待神威/龙啸/觉醒复验和龙枪强化/其他铭文，后三职业尚待。

### 2026-11-30 11:39：燃血计数契约修复、强化两技能进入候选

- blood11558正常部署READY GS21528/Gate10736。首suite113449未进入战斗，因为角色创建8s超时；Nameserver/DB日志确认对应自有角色897在13秒后才创建成功。probe_skills只把1005创建等待放宽至有界30s，战斗/技能等待不改；不能把该超时算技能失败。
- suite113606自有898真实攻击没有12111，最新GS日志定位Aura.SetExtraData只能首次写入、必须Reset再写。现仅计数处显式ResetExtraData(0)+Set，未放宽引擎契约；58058构建通过，待新binary部署复验。先前失败报告保留。
- 新强化突刺1304真实1204命中，nativeX2固定减防后X1百分比，snapshot上下防御差值钳0并3秒实际13040回滚；只移除自身旧标记。强化钩镰1305以nativeX3（rank3=20%）自然额外一层，真实13050五秒间隔，五层后nativeX2（rank3=50）额外伤害/范围半量并13051一秒间隔。X2/X3单位是明确重建，C#无该两技能文件；三个状态Index/时长来自实际客户端，不造新槽位或资格。保持五层/自有变体迁移，额外伤害在原生增强/抗伤与招架前结算。
- strengthen候选18371/5128引用/新错0；计数修复58058已包含上述源码，47031隔离链接完成待部署。当前无活动探针；下一步正常部署strengthen候选，先把燃血与神威/龙啸/觉醒套件实际跑通，再测强化。后三职业尚未开始，GUI=false。

### 2026-11-30 11:54：燃血、神威与龙啸基础通过，扩展参数边界修正部署

- strengthen46029正常部署READY GS12824/Gate13780。suite-spear-blood-support-114112：blood-base31.6s、fast22s、duration37.4s、dual27.5s、incoming45.8s全部通过。真实伤害100/50门槛、8062/15062ms等原生帧量化时长、双模式两个计数，以及六个自有951怪真实60次负伤触发3%抗伤并回滚均通过，计数不再重复SetExtraData错误。realm-fury34.3s、roaming24.7s、self34.8s通过：普通2191防20对照真实圣伤、到期停止，自身120%增强及防御回滚；roar-flat26.4s正确目标/固定伤害和12180标记通过。
- Roar衰减初测失败保留；追加实际101等级和参数核对后，suite114740确认rank3但额外防御仅4应20，非等级问题。已定位本轮新实现直接访问ExtraParam X5/X6越界（原生仅4格）。新class_skill_extra.cpp/h按实际spell_var的ID/等级/铭文独立读取扩展X5..X12，只读进程缓存；不扩展ExtraParam、Aura持久化或网络ABI。所有本轮Spear中X5/X6访问改独立读取，后续其他职业可复用。副表只在正常启动加载，热重载需另做显式刷新，当前部署均正常重启。
- 87660gameworld构建通过；14361隔离链接成功。spear-extra-params-candidate配同SHA当前aura，正常部署正在执行，未计复验成功。待续跑roar-decay/far/两觉醒和strengthen实际测试。
- 当前剩余龙枪包括部分附加铭文、原生2/积雷3次突刺计数（已核参考铭文数据计数2/3、周期9999ms，不能只读主技能JSON）、影雷/地场等；随后战士→道士→法师。所有GUI=false，未宣称全职业完成。

### 2026-11-30 12:04：参数修复复验全部通过，突刺次数和350协议构建中

- extra55934正常部署READY GS3128/Gate19996；数据仍strengthen18371，binary class-skills-spear-extra-binary。suite-spear-extra-verify-115643六项全部通过：roar-decay30.2s真实满额20到逐层衰减/回滚、far23.6s真实远距下限、1216/1217两觉醒10.7/10.8s真实双NPC范围伤害与连接存活、强化突刺34.5s防御钳0快照/3秒回滚、强化钩镰38s自然两层与真实五层50伤害/5层上限。上轮衰减失败确因越界，不是等级；新副表已实际验效。圣伤UI映射仍保持原Gate安全边界，未把native32复制到WS32。
- 新突刺次数实现：参考铭文数据最大2/积雷3，既有10s周期按串行队列恢复；用原生可保存cooldown事件12040/41/42表示消耗，不扩大DB字段；正常施法仍校验目标/忙碌/MP/原组限制。每次实际施法消耗，CD接口只绕本技能的普通单次CD；保存重登不直接补满。native新295九字节→参考WS350十四字节（技能2/次数6/毫秒10，保留字节0），原生长度表与名称表已配套。每秒同步自有角色显示/恢复，无假成功包。
- 46643初构建新分配器static_cast类型不兼容，已按现有接口reinterpret_cast修正；18217gameworld与test_ws_protocol构建通过，实际500项边界通过（包括350偏移、空次数、负毫秒/无技能/截断拒绝）。GS ClCompile51577成功、Gate ClCompile成功；net静态库5366正在补编原生295长度依赖，随后必须隔离链接GS/Gate配对部署，禁止直接覆盖在线EXE。
- 当前没有活动WS探针；probe_spear_charges已写，验2/3连用、1306耗尽拒绝、10秒只恢复1次、真实350以及正常小退重登不补次数。尚未部署/验次数。新Skill参考追加ExtraParam4边界、AuraExtraData写入契约、自然移除触发、Holy语义与铭文计数来源，安装副本最终同步待收尾。


### 2026-11-30 12:28：网络库配套归档完成，充能隔离链接及后续铭文候选

- 保持原分支/HEAD和既有修改。net对象5366完整构建成功；随后76932显式归档net_core、net_lua_external、net_lua_external_responses、net_lua_internal均成功，避免只编net对象而继续使用旧NET_D.LIB的295包长。43073正在隔离链接charges GS，随后Gate配对。当前在线仍GS3128/Gate19996 READY，没有活动探针。充能候选仅附同SHA aura，等待双程序部署及spear-charges三项/spear-intermediate三项真实验收。
- 后续源码（尚未编入charges binary）补1203自然战痕/怪物易伤、1204命中加速、1208单体撕裂/真实12080雷殛范围子技能、1210落点12100持续场/实际12103子技能伤害与慢速/乱阵敏捷快照/游龙普通怪加伤麻痹；1207怪物扫描补TargetPt。源与隔离spear-runes-candidate配套，18409节点/5156引用/新增错0，保留法师2555两项原有警告。尚未部署/验证，不计已完成。实际客户端四个状态Index来自客户端表，未造新技能槽或资格。新数据生成器表头/类型行问题已修，候选最后生成及验证成功。
- 显式重建参数：横扫X3按百分比怪物易伤5s；持续场3帧慢速2s，原生场5s/1s延迟/2s间隔；突刺加速3帧且保留原生X3时长。凌云第三铭文原表已有700ms硬直（其余875ms），保留，不重复缩短。未来验收工具probe_spear_runes已写，仍需真实部署运行；不可把候选静态通过当行为通过。


### 2026-11-30 12:42：突刺次数与保存已实测通过，附加铭文已上线待验

- charges版70168部署READY GS21704/Gate18920，最初suite-spear-charges-123014第二次攻击1306；定位CoolDownTriggerType=0实际是spcdtOnPrepare，先前误认OnCast，准备阶段还写旧本体/组CD。已只为实际充能1204跳过该单次写入，保留其他技能与外部组限制。rune-ready91077构建/67109隔离链接，99977正常部署READY GS10028/Gate18156。数据spear-runes18409已上线，Gate沿用已配对350版。
- suite-spear-charges-123428三项全部通过：two53.9s、three40.9s、save41.7s。真实2/3连用命中、350逐次减少、耗尽1306且无伤害、10s只恢复1次且可用；角色931/932正常小退在5.562s内回到场景仍为0次，后续只恢复1次（下一次剩8375ms），没有小退补满。
- suite-spear-intermediate-123132 execution34.7s通过：2191普通高防怪零基础伤害情况下自然真实必杀。focus两次失败保留，最初错误推测距离；按原生error_code_name确认1288为施法控制限制，实际1102蜘蛛第五次攻击后施加控制，god并不免控制。改用已独立成功的951无控制高闪避怪逐个正常攻击，仍严格20次/变体、rune0有闪避/rune2无闪避及玩家仍可闪避；当前28257正在跑，不计成功。
- 尚未部署新源码：初级1215按12080状态实际GetSpellID选择1607，避免已学1208将其替换；盘龙仅对参考C_01标记可招架的龙枪玩家物理技能生效，近身龙啸/凌云场/雷殛不算近战。72718构建与70017隔离链接通过，parry-book候选同SHA当前aura，待当前探针结束正常部署。真实书籍使用/近战剩余比例/虎痴回血/近身远程排除工具已写，未计验收。
- 附加七项spear-runes、书籍、招架以及其他龙枪边界仍待；随后战士→道士→法师。当前所有GUI=false。


### 2026-11-30 12:52：专注NPC与玩家边界闭环，初级及招架版已就绪

- parry-book58613正常保存部署READY GS12332/Gate19124。当前数据仍runes18409，binary class-skills-spear-parry-book，Gate保持350已配对版本；新源码含1215来源和龙枪玩家招架分类。
- NPC部分保留suite-spear-intermediate-123907原始结果：普通20次含4次dodge，专注20次全命中。其玩家段失败不能归咎于技能：80级准备超当前等级范围未生效；后续实装躲避项链还要求12道攻，刺客正常1797拒绝；最终改60级与无道攻要求的辟邪手镯两只，真实敏捷19>准确15。另定位跨图前提错误：c先在174打怪，默认GM坐标跳转保留地图，而v在142，未形成任何真实玩家攻击。jump辅助新增可选scene参数（旧调用保持），显式同图142、场景加载39、互相可见、HP上限与敏捷前提均断言，记录真正97flags。
- suite-spear-rune-acceptance-125123 focus-player23.7s通过：在实际同图19敏捷玩家上仍有dodge，专注未绕过玩家。没有更改服务端命中机制来迎合错误fixture。当前27288继续真实技能击杀回血及七铭文、两书籍和四招架测试；失败即停，未完成不计通过。
- 技能参考已同步安装并官方验证，仓库/安装class-skills.md SHA均26EFC49A044D5B3E5289DC7E32BDB18AEFE1DB82A7A608680367BCDC4519E1AB；稍后仍需补本次跨图/准备边界经验。所有GUI=false，后续战士→道士→法师尚未开始。


### 2026-11-30 13:04：龙枪本轮修复验收收尾，按顺序转战士

- 新增完成：`suite-spear-rune-acceptance-125340` 真实技能击杀回血29s、缠杀速度/回滚29.7s、乱阵敏捷/回滚32.6s、单体撕裂30.5s、雷殛邻怪范围12.2s均通过。回血原先方向突刺攻击同格召怪未命中，改真实锁定单体龙啸正常击杀，未GM制造击杀。Tracked在41清旧场景可见集，保持异人断言；组合runner增加唯一case名称校验，招架名称加前缀避免覆盖回血报告。
- 撼地125340/125656失败保留：12100场真实出现80帧，但没有12103施法包。定位隐藏12103武器R掩码3与龙枪父1210掩码64不符；仅此子技能精确3→64，未全局关武器检查。field-weapon候选18409/5156引用/新增错0（保留法师2555两项历史错），78880正常数据部署READY GS6520/Gate1312；二进制仍parry-book/350 Gate。
- `suite-spear-rune-acceptance-125851` 九项全部通过：field21.5s真实子技能伤害及五秒后停止、bleed17.6s真实自然流血/到期、vulnerability19.3s怪物易伤状态/到期、dragon26.2s实际30006书籍消耗与初级1607且不继承高级雷殛、thrust28.5s实际30106书籍消耗与1219真实伤害、parry-base34.3s、gold30s实际剩余60%/40%上界、heal61.6s实际45HP回血并补偿同窗119撕裂、ranged24.1s近身龙啸不误算近战。前段玩家真实闪避已在125123通过，NPC两个20次及自然必杀见前记录；没有重复已通过的无关用例。
- 本轮龙枪所有已发现功能断点已实现并完成所列验收；未独立量化的易伤15%、特定减CD/多盾/其他组合及GUI边界明确保留SPEAR.md，不宣称恢复官方所有数值或全部组合验收。继续下一个职业战士，然后道士、法师；全任务尚未完成。
- 战士预备清单已确认客户端根为1030..1051，参考主体1430绑定1032等，不可直接开放主体ID替代真实根入口。当前仅只读建表，尚未修改战士代码/数据。分支仍codex/ws-sync-105 /1480848c，无活动探针，用户Quest.uc保持。


### 2026-11-30 13:31：战士两觉醒通过，盾甲/金钟已部署开始验收

- 战士根技能19项为1030..1051；参考主体1430绑定1032、1431绑定1033等已核对。首次warrior-direct-baseline-20261130只做诊断：原fixture找不到99900002初始武器且部分目标非邻格，不能拿普通攻击零命中判服务端错；新验收显式GM准备自有匕首并确认129。两觉醒原始OnExCast1=0且1438/800ms攻击晚于1000/750ms实例后摇确有功能断点。awakened候选18414/5162引用/新错0，8891正常部署READY GS18168/Gate4336。
- `suite-warrior-awakened-131145` dragon-sky11s、shattered-mountains10.8s均通过：正常1044/1045学习根入口各真实命中两个NPC且各一次，1045实际10450投影技能包和施法后1010连通。保留WS系数X1=.8/.9、1438/800ms攻击时间与5分钟CD，不抄C#2.5/3、120/60s；总实例1500ms覆盖攻击并关闭等级压缩。投影按参考是技能特效通知，未伪造独立NPC；GUI=false。
- 新warrior_skills.cpp/h实现盾甲三状态实际魔防/厚甲/长歌、玩家减速免疫（从负面Aura实际A/B走跑速度正间隔识别）、金钟4/6魂物理减伤、玩家实际反击且不反射反射、自然未消耗每魂减5s本体及原组CD、玩家吸血降低含末魂快照。私有bullet缓存Init/UnInit清理，无DB/消息ABI扩展。29525gameworld构建成功、91567隔离链接完成。
- Defense候选18437/5189引用/新错0，保留法师2555两项旧警告；32985正常部署READY GS13676/Gate6280，Gate仍既有350版。盾甲/金钟原20s/120s及组5/6CD保留，客户端真实状态5/5/10s、4/6魂10/15s保留；神威X4按3/5%魔伤抵抗、金钟X3按额外玩家吸血降低是明确重建，未称C#权威数值。当前warrior-defense十一项实际验收正在执行，尚不计成功。
- 类型差异已直接解密只读核对：实际WS客户端这七变体CastType均5，C++native枚举5为Total，服务端旧表0是错误被动映射；候选正确native1，客户端保持5且SHA372e7b6e70eb8ad3ac94a9f9ec7d39bdaa52d690f4cd9b50d326643cab5a565c未改。先前客户端候选脚本的0前提断言失败，在任何输出/源写入前停止；确认后移除无用脚本，改read-only audit_warrior_client_types.py，warrior-client-cast-type-audit.json七项全通过。没有改客户端配置/加密文件。
- 仍待战士其他开关/攻击/野蛮狮吼及附加铭文；之后道士、法师，全任务未完成。工作分支codex/ws-sync-105 /1480848c，用户Quest.uc保留，无新提交。


### 2026-11-30 13:45：战士两项防御技能十一项验收通过，继续普攻与开关

- `suite-warrior-defense-133110` ward-base13.6s、thick13.2s、long18.3s、player-slow62.6s通过：实际魔防/厚甲物防增量、5/10s自然回滚、正常伤害仍在但玩家减速被挡、到期后正常30s龙啸CD再击减速恢复。首个bell-0因可见旧战斗角色失败保留；工具增加最多30s等待正常可见性/离线消息，始终不忽略异人、不移除角色。
- `suite-warrior-defense-133551` bell-0 37.7s、r1 43s、r2 27.1s、r3 29.9s全部通过：4/6实际层数、每次真实物理命中仅耗1层、实际减伤上界、每层实际玩家反击、耗尽移除。末项NPC失败保留，定位fixture951火焰沃玛使用3664/3695魔法攻击而非物理，未改服务端来迎合错误场景。
- `suite-warrior-defense-134043` bell-npc15.5s（949恶蛆，按实际攻击技能表确认物理类型/一次一魂、HP下降且无NPC反击）、bell-magic26.6s（实际玩家魔法伤害不耗魂不反击）、bell-natural-refund98.1s通过。六层自然15s到期后于约91秒正常再施放，早于原120s，证明本体及实际group6减30s均有效；全程未禁CD/强制触发。至此11项已全部覆盖，GUI=false，X4魔抗与X3吸血幅度仍是明确重建且未独立量化，不冒充参考数值。
- 新read-only cast-type-compat审计限定六职业151个可装备根；WS5并非一律native1：攻杀1032含被动准确及启用逻辑，另法师2557、道士3025留对应职业逐根审查。工具将未知映射标review，不批量改型；装备、怪物及已验收妖师不扩本轮范围。
- 当前GS13676/Gate6280 READY，data18437，binarywarrior-ward-bell；新warrior-combat正在验证邻格真实普攻与根开关1033/34/36/38/1042/1049/1050→主体1431等。1048按参考角色数据注释是KeepTarget持续追击意图，不应凭协议空包伪造成瞬移；仍需核对真实客户端/原生链。战士未收尾，之后道士、法师。


### 2026-11-30 D盘再次恢复与中断文件核查

- 同分支codex/ws-sync-105，HEAD已由用户提交推进9eef8c29，既有脏修改保留。warrior_skills.cpp恢复为7484字节完整版本；失败的新增mark写入未落盘，char_modifier268未变，现apply_patch重新追加新五开关phase0/2/3及分派。
- 中断前routing binary正常部署READY GS11464/Gate5220；suite-warrior-combat-140017刺杀32.2s通过，后续moon受磁盘153/11及路径丢失中断，未计成功。runtime/bin/commonconfig实际独立目录，最初错用repo aura被输入SHA检查拒绝、未停服，已改runtime基线。
- warrior-attacks-candidate：空根1042/43/49/1050/51准备、学习主体1435/36/37/1450/51、一次状态消费与真实伤害链，天威原生碰撞冲刺；18496节点/5262引用，无新增错误，2555旧警告留法师。未部署或验收。详见WARRIOR.md。
- 断盘后runtime ready=false，多服务已退。铭文线程先独占构建及生命周期恢复，技能侧仅独立源码/候选/文档，待窗口释放后继续实测。

- 等待铭文窗口期间继续补：强化攻杀1132下一击准确/额外伤害、原生事件CD及快照清理；强化冲撞1135仅成功推退后真实11350额外伤害/六秒速度回滚；爆炎1435逐距离原生X1/X2/X3与崩山X3百分比一次准备快照扩三线；天威1450按已核对盾Aura区分加伤及灭法/断钢原生X4概率破盾，额外X5通过独立副表读取；战士技能对盘龙招架白名单。当前源码尚未构建，warrior-attacks18535/5294静态通过，新增探针均仅语法通过，不计实测。
- 雷霆惊雷印按WS描述明确不生地场、延长慢速；雷泽印增强慢速私有X4快照250ms=4帧/7秒为明确重建，普通/奔雷188ms=3帧/5秒。候选未改在线数据；天威参考铭文数据存在rune1开关错指rune2，未直接照搬。


### 2026-11-30 14:35 战士主攻击链实际验证

- 标准gameworld构建63577成功（本次未SDK/PCH冲突），隔离链接28293成功；47195正常保存部署warrior-attacks18535 READY GS22928/Gate10252，包含最终铭文修复。
- suite-warrior-combat-142917 normal25.3s/stab31.4s/moon30s/fire30s通过；sun30s失败保留，真实切1434但无95/97。旧OnEx6694为Char79要求锁定→Char5单体伤害；原生逐日应4格3线/max4目标，改r0/2/3为103重新范围扫描/实际伤害，rune1本来393范围伤害保留。warrior-sun-candidate静态5294引用无新增错误，正常部署90179中。
- suite-warrior-combat-143249 explosion35.3s/thunder38.1s/dragon31.9s/basic-fire30.5s/basic-moon30.1s全部通过。雷霆实际1437一次、10490三次负伤害、目标慢3帧并自然回滚；一击准备只消费一次。天威邻格真实伤害通过尚不等于三格突进通过。
- 已给装备独立任务共享源码和构建窗口（不影响当前在线已加载版本），本线程不再改公共C++或构建链接，先完成逐日data-only部署及复验再移交在线窗口；装备不改战士物攻默认。

- 逐日第一轮sun area-only配置部署READY GS10612/Gate23600，warrior-sun-live-20261130仍失败（无1434伤害），不算通过。进一步读ResetTimeParam/ExDoEffect确认仅m_nExCastTime>0才调度，r0/2/3原0，r1原250；旧“锁定丢失”仅是图中不适合范围的设计问题，不能冒充已证明的唯一根因。warrior-sun-timing-candidate保留area扫描并补250ms，r1保持，静态通过，正常部署70424中。

- 70424正常部署timing候选READY GS5220/Gate23440。suite-warrior-sun-143953四变体sun-r0 31.4s、r1/r2/r3各30s全部真实1434负伤害、连接存活、无业务错误通过。零时间排程断点已复验闭环；没有把area-only失败计通过。后续三格突进、强化/控制/铭文仍待。

- warrior-dash-live-20261130真实目标在四格外，已验证空路后从(32560,3696)到(32560,3600)三格，目标不动且1450实际-75；charge-live角色前进四格、低一级目标推退四格；roar-live普通949实际10370五秒控制、零伤害且自然到期。enhanced-charge-live成功推退后11350仅一次-34、速度加成及六秒回滚断言通过；enhanced-power-live自然第四击1430-16准备11320、准确17→20，下一击1030-59后消费/准确回滚，未在事件CD内重触发。全部自建角色，错误为空，GUI=false。

- 继续被动审计发现1032r5OnEquip=0，1430r5所有主体处理器空，无法自然计数/攻击。独立warrior-power-wave-candidate18547/5309静态通过，未部署：恢复原6020准确/计数、原X3倒计数和flag1准备；NPC主目标才扩原14309五格三线/五目标，玩家仍单体；伤害取已有14308/14309变量，不凭空发新数值，保留1430实际伤害以兼容强化1132。参考C#该r5对所有目标范围，与WS“对怪物范围”冲突，按WS与原生双子技能设计区分。

- suite-warrior-variants-144853已通过stab-r1/r2/r3、moon-r1/r2/r3、fire-r1/r2/r3、explosion-r1/r2，thunder-r1失败保留：主伤/4帧慢/7秒回滚都通过但无场子技能。源码查Char7 caller与missileVOffset重复叠加，r1落2格而普通0，独立field-origin候选把r1caller改-1、r3改2均抵消描述符，保留资源/范围/周期/子技能。
- 叠加戮兽独立候选为warrior-wave-field18553/5313静态通过；20150正常保存部署READY GS13492/Gate15092。suite-warrior-variants-150316 thunder-r1 42.3s与thunder-r2 40.3s通过：r1实际场伤/4帧慢/到期回滚，r2实际无场/3帧延长慢/回滚。当前奔雷用例结束后应按pause-file机制退出并移交装备/幻影任务在线窗口，未跑项续接，不把paused(2)视为失败。

- suite-warrior-variants-150316 thunder-r3 39.7s通过；61392在当前probe正常清理后输出paused/next_case=dragon-r1，已退出，无活动探针。15:06正式把在线生命周期及联机窗口交装备/幻影任务；交接SHA记录equipment-window-handoff-20261130.json，data18553。共享C++/构建此前已交给对方并冻结。恢复后只移除该pause-file、从dragon-r1续跑，不能将停顿视为测试失败/整suite完成。

- 15:17只读核对分支仍codex/ws-sync-105，HEAD由用户提交推进3e246654，保持全部提交和脏修改。本线程无WS/构建/生命周期操作，独立准备了基础剑术NPC命中/玩家闪避排除探针，语法通过未验收；后续道士/法师只读入口清单53根、21个空处理器候选供逐根审查，未提前修或计通过。装备/幻影任务继续占用在线窗口并追肩甲额外Phy1的真实来源，不放宽测试断言。


### 用户要求新增道士/法师并行任务

- 已创建道士01a22b57-e6f3-7eb2-a4a8-a65e04f2afbd、法师01a22b58-1514-7821-8ef8-8438a7133005并确认启动；本线程继续战士。保持codex/ws-sync-105，实查HEAD3e246654，无新分支/worktree。
- 新任务仅独立新模块、Tools/ClassSkillAudit/Taoist与Mage目录和集成.patch，公共C++/CMake由本线程按窗口整合；各自进度/WINDOW_REQUEST供只读跟踪，MDF候选必须按最新运行基线串行重生成而非整文件互盖。全局记录/安装skill统一整合。装备/幻影任务当前仍持构建与在线窗口，未重复启动服务。详Documentation/CLASS_SKILL_PARALLEL_COORDINATION.md。

## 15:59 基础射击临时修复

见ARCHER_BASIC_PROJECTILE.md。旧WS96零目标/95真目标明确复现；四行恢复OnCast现有101链并清额外伤害时点。正常部署READY GS11808/Gate14020，最终2041r0/r1/r2及2059各一正式真目标/实际负伤害，通过。未学习初级1284失败证据保留，补学习后通过；GUI=false。恢复warrior-variants从dragon-r1继续，装备新槽与最新二进制不回退。

## 16:06 战士多列扫描修复复验

suite-warrior-variants-155857天威三铭文通过；戮兽初次160044失败保留，确认多列扫描方向不符提前退出，改两处为continue。gameworld增量构建75286/隔离链接93905成功，warrior-multiline-candidate正常部署71510 READY GS21492/Gate17048，保留装备4468兼容基线和基础射击配置。suite-warrior-final-boundaries-160453已有NPC同次两目标及玩家邻近不扩散通过，碎盾/招架/专注仍执行中。原生启动有既有空怪模板场景错误，不宣称全局日志无错；本轮自有施法业务错误以各报告为准。

## 16:15 本轮收尾

最新状态（16:15）：codex/ws-sync-105/3e246654保持。弓手2041三变体与初级2059正式发射目标已修复部署，四项WS通过、GUI待确认。战士天威三铭文/戮兽双怪与玩家隔离/碎盾两项/招架两项/基础剑术30对30与玩家隔离补验通过，本轮所列核心WS验收收尾，未量化组合/数值及GUI详WARRIOR.md。GS21492/Gate17048 READY，GS038A602E…，保留装备新槽。道士/法师候选已冻结，尚未公共集成或WS验收。基础射击文档及安装skill已更新，官方quick_validate通过。
最终证据warrior-final-boundary-acceptance-20261130.json及archer-basic-projectile-acceptance-20261130.json。本线程全部探针正常退出，无活动WS。

## 16:55 并行合并候选与窗口纠正

实际道士已获用户明确移交并上线core/support18564，主聊天旧交接判断已撤回，经济只完成net_core单条归档后暂停，无运行服更换。当前以道士PROGRESS及协调文件最新段为准，GS3444/Gate9256。主聊天stage_parallel_core第一次因重复3019断言拦截，未写runtime；改为检测并保留已上线五根core，再仅追加法师两觉醒与2555安全隔离，parallel-core-candidate-20261130静态18566/5333通过、无错误或旧警告、原MDF18564节点/其他职业行保持。该候选尚未部署，Mage公共模块接入仍待窗口；不能把静态合并当联机成功。

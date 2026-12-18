# 七职业左键/先播/prepare 审计与修复候选

已只读解析当前00041内全部372个玩家技能UPK、2589个MMOAbility，0解析失败。`ALL_PLAYER_ABILITIES.json`保存实际路径、ID、RuneSlotID、bClientPlayFirst原值与完整common/client属性。未把同号不同职业包混为同一技能。职业枚举以本服char_def.h真实顺序为准。

| 职业/枚举 | 基础普攻 | 实际原生自动选择器 | 本次发现与处理 |
|---|---:|---|---|
| 战士0 | 1030，先播true | 11C8AF0 | Native与GS多buff优先级不同；已在GS验证buff/已学父子技能/强攻计数/被动槽/mana后保留合法客户端child |
| 法师1 | 2530，true | 11C6200 | 请求已选技能进入共用发送/先播；GS没有同类额外左键ID提升，未改资源或动作 |
| 刺客2 | 1530，true | 11CA970 | 独立有序选择器，无妖师式额外左键提升；另已纠正节奏策略职业枚举命中 |
| 弓手3 | 2040、2041，true | 11C6C80 | 发包/先播前已选2040/2041，无需全局false；另已纠正节奏策略职业枚举命中 |
| 道士4 | 3000，true | 11C6200 | 没有同类服务端额外提升；另已纠正节奏策略职业枚举命中，资源/动作不动 |
| 龙枪5 | 1200，默认false | 11CAD30 | Native有序record与旧GS固定优先级不同；已验证合法扫击phase、龙附体来源、云势及已学父子技能后保留请求 |
| 妖师6 | 3200，true | 11C6200 | Native选择图默认3200，GS另提升3201/3217；两个noRune独有先播true形成同serial缺实例跳过，已给双成员资源候选false |

## 共用原生链

`11C5750`按实际职业构建策略，`11C5A00`调用策略vtable+20；`11AAA10`先选择最终技能再发送，在`11AAFAC`调用`AD1930`执行本地先播。`AD1A29`测试ability+44C mask04，false不创建本地SpellComponent。服务端prepare `AD148D`同一mask04；false在AD1494走AD1533正常建实例，true且serial相等则假设已有同ID实例，找不到在AD1903退出。共同引擎机制不等于所有true配置都坏。

原生factory/jump-table/vtable解析与有界helper调用图在`SELECTORS.json`、`CLASS_SELECTORS_NATIVE.txt`、`LOCAL_REQUEST_NATIVE.txt`。主调用已从真实callee边界解码；补充宽范围dump可能包含邻接函数，不把邻接字节当作本函数证据。

## 战士、龙枪具体错配及GS修复

战士native优先helper链：11C89D0→1450；11C8890→1437；11C7DE0→1434；11C8090→1433/1436；11C7F70→1435；11C8250→1430；11C8370→1432/1451；11C8680→1431，最后普通1030（部分状态另有目标距离/角度检查）。旧GS先1430，再1451/1450/1437/1436/1435/1434/1433/1432/1431。多个准备态成立时，客户端已先播A、服务器却回B，B先播=true则可能找不到本地B实例。

龙枪native `11C5020`按序构造record：1602(父1208)、1607(1215)、1603(1210)、1604(1210)、1601(1203)、1600(1203)，`11CAD30`按顺序命中即返回。旧GS为1604>1603>龙附体1602/1607>扫击1601/1600。扫击两phase与其他buff并存同样不能任意重写。

生产只修改`warrior_skills.cpp::SelectAttack`及`spear_skills.cpp::SelectAttack`。保留客户端合法child；不是无条件信任143x/160x。缺buff、已消费/NeedRemove、强攻未就绪或未在被动槽、错误龙来源、错误扫击phase、未学父子技能等，不走保留分支，继续旧权威回选。半月按当前smart目标数及mana判断，关闭自动扫击清phase回1200的既有行为保留。正常`CRole::CastSpell`后续武器、CD、资源、目标检查未跳过，原OnPrepare/OnCast消费未改。

不改伤害、速度、额外攻击、硬直、技能次数、Shift普攻入口、网络serial或全局先播标记。pending aura过滤防止选择已消费准备态。当前合法请求的保持不代表放行其余施法条件。

生产对象`production/warrior_skills.obj` SHA256 **259DA836801FE1BE479F6D520BA77EB7E7DE770C1C462219F6E924A03C151170**；`production/spear_skills.obj` **BAC0AA2E1207ECAB07D34F5CD746B9B45AA6B5271B9EC0C0C00F31BB86031301**。使用实际release-publish-v2 MSVC参数编译exit0，根任务统一链接部署。

`prepare-selector-checks.py`直接提取两个生产SelectAttack函数，engine边界mock，31884项多buff排列/强攻计数与被动/低mana/过期aura/扫击phase/自动模式退出/选择不消费测试通过。没有把这个测试声称为游戏伤害、冷却或渲染实测。

## 妖师实际复现与候选

实际own192诊断共37条：rune0共36条，before0→after0；rune1一条，before0→after1。全部真实weapon13、attitude0、model12。clientFirst=-1是未读取，不能当false；PlayingAnim字段可能是旧动作名，不等于动画已播放。用户另明确左键自动无动作、手按有动作；日志各行不记录输入触发方式。

冻结3201单字节候选见`../v63-sorcerer/SORCERER_CANDIDATE_MANIFEST.json`。追加3217见`../v63-sorcerer-3217/SORCERER_CANDIDATE_MANIFEST.json`，最终同时包含两个修正的00041整包 **7C4F788752FAD9CCFA54D69C58CB4817353E258DCFD10EA68BCB90F166303B52**。每成员仅显式bClientPlayFirst Bool值1→0，plain与cipher各1byte；其他全部包成员/属性逐项保持。没有改铭文、持久或玩家物品。

当前live男女00025成员哈希与已部署v60验证产物一致；从其已验证解密文本回查男女UM/WP_Up，各自Cast_DemonBall_New_1/2共8条引用都能解析。它们不是本轮新增资源回退，00025完全不改；手按已有动作也支持本轮应修prepare跳过而非再猜动画资源。正常/损坏、左右输入、男女与各铭文分支渲染仍待真实新客户端验收。

## 额外独立发现与边界

共享`ws_privilege_runtime.cpp::MainSpell`辅助自动3200分支先3217、else3201，和手动提升优先级相反；已给root精确位置，本子任务不动冻结共享文件。

`ws_physical_cadence_policy.h::Base`原把class2/3/4映射成3000/1530/2040，而实际枚举是Rogue/Archer/Taoist；调用方直接传GetClass。本轮已按root授权纠正：引入真实char_def.h，用clsRogue→1530、clsArcher→2040/2041、clsTaoist→3000；其余职业也改用真实枚举名，避免再复制错误数字。Base只把既有策略命中正确职业；Frames、Clock、武器/攻速、恢复时长公式与所有配置完全不改。214项真实枚举、跨职业错误ID拒绝、普通/替代攻击族与原有时长/Clock检查通过。

该header只有physical_attack_cadence.h引用，后者仅role.cpp及char_spell.cpp引用。新增增量对象role.obj SHA E2FB7CDB2274E5BEC76D4882B1AC4BD8428F0703CAD74C0440EFFE0795399D89；char_spell.obj SHA7E39D3946CD672F107F0AD44CBA9EDC3FB1F0A01DFDC753262F90A9E10DF4711。259D/BAC0对象保持原样。role/char_spell源码本子任务未改，只对当前完整生产源重新编译，保留其他并行修复。

本子任务未覆盖现场资源、停服、重启、修改真实玩家或操作远程；所有GUI结论均保留待验收。没有宣称“所有职业所有动作已实机通过”。

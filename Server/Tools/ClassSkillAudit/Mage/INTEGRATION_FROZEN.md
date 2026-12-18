# 法师集成冻结确认

**16:22阻断更新：禁止将冻结旧模块的2559星陨玩家分支作为完成候选上线。** 自审确认GetAttackRandom对应m_llAtkRandom仅在构造/Init清零、当前代码从不写入，旧玩家系数实际丢失。修正版在`next-version/mage_skills.cpp`（同时含2741补充），差异`next-version/mage_pet_strengthen.diff`，待协调者解除冻结后替换并重建；冻结三个文件本身SHA未改变。首批2551/2552/2553/2560可按单独core候选继续，不能直接部署含2559的starfall/void整包。当前正在做修正版公式隔离执行验证，未WS。

已响应协调记录16:00冻结请求。以下源码与公共补丁自本确认起不再修改，直到协调文件明确解除；此确认不授予本任务共享构建、部署或WS权限。

| 文件 | SHA256 |
|---|---|
| D:/1.05/1.05CQYH/CQYH/Server/NewServer/inc/gameworld/mage_skills.h | 5840a90be55ba82813bf24a33b18c708651315d9bc2f37a2f15c8d8a32f922f8 |
| D:/1.05/1.05CQYH/CQYH/Server/NewServer/src/gameworld/object/mage_skills.cpp | bcfc7b25b22c68f07350f9d77d79a0477fd13e9813aa26a235531608e6ac7f6e |
| D:/1.05/1.05CQYH/CQYH/Server/Tools/ClassSkillAudit/Mage/PUBLIC_INTEGRATION.patch | 3382f2f0ee19189fbf465e3d548087342afac07157a013469fbb9e12d8fddd4f |

适用最终候选：starfall-candidate，18578节点/5358引用静态通过。已针对2041/2059基础射击基线变化串行重生成，当前隔离差异验证61个允许技能单元格、25个追加MDF节点通过；历史拦截证据保留starfall-baseline-drift-evidence/blocked-drift.json。部署前仍须按最新runtime重新串行生成，不可整表覆盖后来修改。

生成顺序：stage_mage_awakened.py → stage_mage_basic_fireball.py Mage/awakened-candidate → stage_mage_support.py Mage/basic-fireball-candidate → stage_mage_arcana.py Mage/support-candidate → stage_mage_elements.py Mage/arcana-candidate → stage_mage_starfall.py Mage/elements-candidate。最终spell/aura/spell_var/missile/MDF均需纳入候选；首批可按core/awakening分批上线，额外回调空表安全退回但不可算功能通过。

已实现候选：2555错误引用隔离；2552一次/2553三段；2551/2560初级技能；2554五格位移/真实过载成本/魔威MaxMP/已学盾复用；2557主动/资源/MaxMagAtk及CurrentMP基数MaxHP快照；2558base rune0三层/次击消费及直接弹丸系数；2559真实场/一次脉冲/原生NPC-player系数/概率附加状态/玩家2秒抗性；宠物追击阈值单行修正。

未完成边界：所有实际WS及GUI均未验收；2557魔法命中未实现，X3时长等重建待证据；2558三个铭文/持续场父串号/伤害比率/双主人未验；2559强化后触发2558未接、附加状态概率/玩家抗性/寿命/换图未验；2738/2741仍待实现；2555/2556权威主体缺失，仅安全隔离；基础技能与各铭文整体仍需正式WS。

语法验证：新mage模块MSVC14.43 /Zs /Y-通过；公共patch已在自有public-syntax副本完整应用并对四个公共CPP隔离/Zs检查（前一增量）通过，最终新增Resolved回调已git apply --check及模块语法通过，协调方仍需重新完整构建。共享源码未被本任务直接改写，未构建共享库/tlog/EXE，未启停或连接在线服。

冻结候选SHA：
- spell.txt: ff146296ead87952427167f1a03f98c3c236534e0f18452081f0d51a07b79772
- aura.txt: b44c3aa389b8b9f9a2f74e07b63139af53d6e30581df008a130fc93286a54713
- spell_var.txt: a83f4045888305a4a510213f6514f85120214e292f9089fa5962e0bcbad1adb1
- missile.txt: 453961d69159d54d5184c0bd1fc179aed9606f464eca15040da2ededebd8102f
- modifier_tree.mdf: 3c8d951caef4e49fbcf2fc3dc851c54ba11a38b40ed829e7fad35cbb82f0b4eb
- manifest.json: 01415802130eee8b9303a10dd29d82ca65c86196210d56242ee47eb492452c14

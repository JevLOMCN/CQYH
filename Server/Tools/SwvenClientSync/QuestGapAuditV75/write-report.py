from pathlib import Path
import json,hashlib,shutil
H=Path(__file__).parent;summary=json.loads((H/'AUDIT_SUMMARY.json').read_text());groups=json.loads((H/'GROUPS.json').read_text(encoding='utf-8'));tri=json.loads((H/'CLASSIFIED_QUESTS.json').read_text(encoding='utf-8'))
assert sum(summary['exclusive_primary_counts'].values())==521
assert len({q['id'] for q in tri['records']})==521
assert sum(g['count'] for g in groups)==521
live=Path('D:/1.05/releases/ws-release-20261201-v2/runtime/bin/commonconfig/setting/quest.txt');assert hashlib.sha256(live.read_bytes()).hexdigest().upper()=='D703C48B78B10063B6A122163D101E71DD7BB488F3B08521B8E1E033A40F7093'
body='''# v75 Green任务全量缺口审计（只读）

基线是本次实际 C:/CQYH/swvenClassis/MMOGame/Config/00000.pak 正规解密的 quest_green.txt；明文SHA F35B0E151B519E4A0DE896A15D8A95BB8174EDC12B7C3C1B8D2F6AD1A68C235D。当前运行服务端quest SHA D703C48B…，GS1DFCCBCF…。Green表1382正ID，运行表1024正ID；Green有861已在运行表，521尚缺配置。这里1382是该版本配置记录数，并非宣称不同职业、等级、前置、活动时间与版本掩码的任务会同时可见/可接。258个缺失记录另有CheckVersion/HideInVersion/CloseVersion，原字段全部保留，未为清单数量取消版本条件。

缺失范围：普通108、突发4、悬赏108、原生256槽范围重复195、超256槽重复106。27业务组、每个ID的NPC接受/交付、自动和条件刷新、目标、奖励、变量、前后置及配置限制，见FULL_TRIAGE.json和CLASSIFIED_QUESTS.json。计数是缺口重叠，不将“模板存在”当作“可接受或可完成”。

## 已交next_quest的直接候选

2011“初识锻石”和2012“初识炼药”：真实NPC6574史娘与6575曹叔均在143、147自动刷新；10至99级、七职业通用、一次完成、无角色变量或隐式事件目标，正常NPC交谈领取各20000经验。PROPOSED_NATIVE_ROWS_2011_2012.json提供现有343列原生schema的两条独立行提案，未写任何共享表。最终由next_quest并入v76，避免同表并写。

10000101“紧急除魔(入门)”→10000102“考验”：NPC6988在102/143/147，考验杀966迅捷恶狼5只@147，真实刷怪可达；奖励80000经验、绑定2326×100，模板/堆叠均有效。10000100日常却依赖角色1191=2，需要真实任务流程更新，不应只开放这张日常表。已交next_quest作为可落地小链，并明确日常阻碍。

## 已装但同样会卡的任务

运行表与Green同时要求：459远山踏雪(九)角色865=500；473地脉镇灵(三)与485决战火龙(序)角色865=2500；499迷林妖树(七)角色258=5；500迷林妖树(八)角色706=1。Role::GetVariable直接读m_nVarList；当前_CheckVariable对vtRole按严格相等检查。已读源与live Lua未发现这些编号的直接写源；ROLE_EVENT_AUDIT还保留所有动态参数写入口，不能把数字检索本身当作全局不存在的证明。

865有独立权威来源：现有章节NPC6609查询雪域威名已经调用GetReputation().GetValue(23)，普通任务奖励也有声望23更新。故459/473/485应针对这些ID和865读取真正声望23阈值，而不是GM填变量或全局把==改>=。258必须在真实上交5份妖树之血成功后推进，706必须在真实阵营选择成功后推进，不能凭进入地图或点击无效菜单授予。均已通知next_quest纳入v76同类处理。

## 大组配套缺口

- 猎魔Qst_Hunt59条：无vtRole目标，普通杀怪自动交付/递进链。共因是猎魔暗使6999未在运行NPC表及启用SCN，不能只加59行。低档10011/10009/10016/10006怪组现有成员已正确；后段还需补部分GroupID。客户端正常SCN导出没有找到6999点，因此后续若按任务导航重建，必须明确标记重建并验证PHX，不能称恢复原厂自动点。
- 特殊讨伐Qst_Special20条：皇城侍卫6998、吉祥7134同样无运行模板/自动点；任务本身主要是常规杀怪目标，可在补真实NPC入口和目标后整组接入。
- 龙卫传承2001..03及五重复：缺6500魏隆悟；天下无双2006..08缺9674古往今，终奖30111模板缺失。后者2007单行虽可解析，前后链未齐，不列独立可交付任务。
- 实力证明2031..34及其后续：缺6401自动点；客户端只有143条件点(auto0)。2033/34还需真正vtQuest1生产者，不能把空目标改为任意交谈。
- 天命觉醒2027..29：NPC已在，2028所需10085/10087/10089组缺正确成员归类；2029还需实际125份90252来源，不能只GM发材料验收。
- 老兵1569..77：1569/1570/1571由next_quest实施；1572/73缺6098和魔气侵入击杀1217生产者，1574/75缺9679及装备回收1218、绑元兑换1219的成功事件，1576/77缺4808及组队挑战领奖1079。现有quest recycle是vtItemRecycle的另一接口，并非新版vtRole1218装备回收功能。
- 兄弟2035..37的NPC4811已在，但1067情谊500/3000/6000没有已证业务源，且要求阈值语义；不可直接当作“无引用错误”就开放。
- 高ID重复106条：当前生产保存仍为256字节重复任务槽，只对10000275有专用已部署扩展。不能只增MAX_REPEAT_QUEST_COUNT改变角色/消息ABI，不能将不同任务共用275完成位。10000280/281由next_quest独立扩展；剩余仍需版本化保存、正常重登与重复领奖边界。

GROUP_TARGET_GAPS.json列34个怪组/地图对。特别可精确补的现有GroupID0成员：10085→302@51；10087→308/309@51、56；10089→321/322/327@60；10103→2700/2701/2702/2703/2704/2705/2707/2716@123；10079→1138/1139/1149/1150/1151@231。模板和真实自动刷新都在，客户端成员身份相符；变更前仍须核GroupID其他业务消费者，保留攻击、伤害、掉落和场景刷新原规则，不造怪物。所有点和成员已交next_quest。

## 27组完整清单

| 业务组 | 缺失 | 有vtRole的变量号 | 缺服务端NPC模板 |
|---|---:|---|---|
'''
for g in groups:body+=f"| {g['group']} | {g['count']} | {','.join(map(str,g['role_var_indices'])) or '—'} | {','.join(map(str,g['missing_npc_templates'])) or '—'} |\n"
body+='''
## 分类与边界

CLASSIFIED_QUESTS.json的互斥优先类别共521条：已交老兵/无相5，高ID其余104，活动/悬赏生成112，变量/事件50，NPC/怪物/奖励引用187，接受/完成/原生schema路由54，版本可见策略4，完整前后链2，待业务复核独立候选3（其中本次确认无阻碍并交付2条锻石/炼药）。另有215条变量目标、116条vtRole目标是重叠统计，不能相加当作任务总数。

本任务仅读配置与源码、写隔离审计及提案，没有改任务/NPC/掉落共享表，没有操作运行服务、远程或真实玩家，没有生命周期操作或新建测试角色。清单一致性检查：27组ID并集=521且无重复，互斥分类合计521，当前运行quest SHA回读保持不变。未做GUI/联机，未声称521条已修好。
'''
(H/'AUDIT_REPORT.md').write_text(body,encoding='utf-8')
dst=REPO=Path('D:/1.05/1.05CQYH/CQYH/Server/Tools/SwvenClientSync/QuestGapAuditV75');dst.mkdir(exist_ok=True)
for name in ['AUDIT_REPORT.md','AUDIT_SUMMARY.json','CURRENT_CLIENT_BASELINE.json','GROUPS.json','FULL_TRIAGE.json','CLASSIFIED_QUESTS.json','ROLE_EVENT_AUDIT.json','PROPOSED_NATIVE_ROWS_2011_2012.json','PROPOSED_NPC_SOURCES.json','GROUP_TARGET_GAPS.json','NPC_COVERAGE.json','PRIVILEGE_INDEX_READONLY.md','audit.py','full-audit.py','audit-groups.py','finalize.py','write-report.py']:shutil.copy2(H/name,dst/name)
print('PASS: 521 unique quest IDs, 27 groups, 521 exclusive classifications, runtime table unchanged; report/mirror complete')

## 最新：五项玩家交互协议

Gate已更新3808EBD9，本地GS16896/Gate5116 READY，其他GS9EE/Manage8E及配置不变。五项双角色协议分项通过，好友与交易库存保存重登通过，GUI交用户验收。资料见WS_CURRENT_PROGRESS顶部和Server/Tools/ClientServicesRepair/SOCIAL_INTERACTIONS_20261204.md。发布补修候选releases/Social-Interactions-20261204仅Gate；旧统一v2不含此新Gate。此轮未自动提交或部署远程。

---

## 追加：礼包与冥想丹 v2

最新统一包为Today-All-Fixes-20261204-v2；最新GS9EE54842、aura46D41329，其他程序不变。1500894七职业100石+2丹，91184每9秒500经验/两小时及重登继续已定点验证，见WS_RELEASE_20261204_V2.md和WS_CURRENT_PROGRESS顶部。下面第一版2D4/18文件为此前发布快照，不得覆盖v2。该修复在5a13eaec提交之后，当前尚未提交。

---

# 工作上下文入口（2026-12-04）

后续接手先读本文，再读`WS_CURRENT_PROGRESS.md`顶部、`WS_RELEASE_20261204.md`和具体专题。历史记录中的旧程序SHA、PID、待办不得覆盖最新结论，已通过项目不重复完整验证。

## 目录与分支

- 主仓库：`D:\1.05\1.05CQYH\CQYH`，分支`codex/ws-sync-105`，保留现有未提交修改。未为本次整理切分支、提交或重置代码。
- 本地实际运行目录：`D:\1.05\releases\ws-release-20261201-v2\runtime`。服务启停使用其中已有ws_runtime/server工具，不另起旧runtime。
- 实际WS客户端：`D:\WSCY\CQYH_无双\CQYH_无双`；登录器源码：`D:\WSCY\CQYH_无双\login-dotnet8`。
- C#参考服：`D:\soft\AAAyongheng\start-learling-english\CYServer\Game`。仅作参考，WS和native协议/职业枚举不同，不能照搬。
- 正确Release构建树：仓库`Server/build/release-publish-20261201-v2`；不要混用早期vs2022旧对象。
- 技能：`C:\Users\Administrator\.codex\skills\cqyh-ws-gameplay-repair\SKILL.md`及其references。工具源码/复现脚本在仓库Server/Tools、Client/Tools与各compat-audit案例内。

## 最新交付与限制

当前统一发布目录`D:\1.05\releases\Today-All-Fixes-20261204`及同名ZIP，基于已部署12月3日修复的现有v2更新。保留`Today-All-Fixes-20261203`作为前一批交付基线；精简新区包不是本次更新包。

12个服务端文件、1个控制台、5个客户端UPK，具体清单/哈希/覆盖步骤见`WS_RELEASE_20261204.md`及包内manifest。最新GS `2D4F2A0A4C5CA0984B2D174993829C90544F3FE5D551C197C5E67525BC2BBC7C`；Gate `3CB4785C3FBE82B44B705CBAD3EA7EEF0DBCDC8DE09D5CDAFA5B37A86D0C368C`；Manage `8E447BF7638920FE413010F62BE6EC71F761FB88D99BF0A755E866DFB3B87B3C`，MDF18701。

远程服务器不连接、不部署、不重启，交用户操作；不要把“准备好发布”写成“远程已上线”。保留服务器自定义item/shop、数据库/IP/分区配置。客户端UPK另外分发，运行中不覆盖。不要记录账号密码和票据到交接文档。

## 今天修复及证据入口

| 范围 | 资料/证据 |
|---|---|
| 社交、查看装备、金币仓库扩格、关闭答题 | Server/Tools/ClientServicesRepair/README.md、FOLLOWUP_20261204.md；compat-audit-20261204/social-inspect-bank-quiz、followup |
| 龙枪晶甲/装备门槛、三发散射、任务1564、榜单 | ClientServicesRepair/FOLLOWUP_20261204.md；followup、promotions-ranking |
| 法阵 | Server/Tools/WsTeleportSync/REPAIR_20261204.md；portal，已确认21法阵/465映射 |
| 坐骑、资源包、七职业铭文福袋 | ClientServicesRepair/MOUNT_RESOURCE_RUNEBAG_20261204.md；mount-activation、rune-bag |
| 战具职业编号/圣灵符 | Server/Tools/WargearRepair/FOLLOWUP_20261204.md；wargear-followup/live-final.json |
| 挂机跑动、拾取、随机继续、保护通路 | Server/Tools/AutoBattle/README.md；auto-battle/live-motion-2、live-loot-final、live-random-resume、live-protection-routes.json |
| 每周特惠/战功登录及心跳停用、榜单空页 | ClientServicesRepair/PROMOTIONS_RANKING_20261204.md；promotions-ranking/live-1.json |
| 刺客左右手、暴击表现、毒药反手/铭文 | ClassSkillAudit/ROGUE_ANIMATION_20261204.md；rogue-animation/live-1.json |
| 四个即时增益及客户端组件/硬直 | ClassSkillAudit/ROGUE_INSTANT_BUFFS_20261204.md；rogue-instant-buffs/live-1.json、client-deployment.json |
| 控制台READY误报 | releases/Console-Ready-Fix-20261204/待统一发布说明.md；console-ready |

以上相对资料路径以仓库Server/Tools为准，证据案例以`D:\1.05\compat-audit-20261204`为准。证据保留原成功/失败，不修改旧失败为通过。GUI观感仍由用户验收；不同分项在不同版本执行，不宣称最后一个GS重新通过所有矩阵。

## 暂缓或尚未完全验收

1. 刺客暴击后怪未死也偶发停攻、空白红字：用户明确暂缓。尚未确定根因，没有部署新的诊断补丁或猜测性恢复逻辑。原生1294拒绝曾在重复已消耗条件技能的自建探针出现，但不能据此断言用户故障就是同一原因。
2. 保护设置所有阈值/勾选的GUI组合、旧422战具图标、满包福袋失败等不是全部已验收。
3. 历史待办包括半兽人营帐手动近战卡位、龙髯黑格唯一根因、剩余未匹配法阵；按具体用户新报继续，不能由早期泛化待办重开已通过任务。
4. 至尊金币物品商行按用户允许暂缓。经济/天赋/六职业既有验收见WS_FINAL_TASK_CHECKLIST及专题，不重复已通过矩阵；保留复杂附件、断电原子性等既有边界。

## 清理后如何继续编译

主源码、Git工作区、正式构建树、运行目录、最终EXE/DLL/UPK、配置、所有备份、验收JSON/日志和脚本保留。compat-audit中的最终`gameworld-*.lib`、对象和rsp/build脚本保留，后续私有精确归档仍可使用；删除的`stripped.lib`是可由最终库和strip参数重新生成的过渡输出。

清理仅移除审计目录的历史ILK、过期候选GS/Gate PDB及过渡剥离库，保留各同名PDB最新两份、所有路径含final/backup/before/deployment的符号。旧候选若需对应调试符号需重新构建；不影响EXE启动和配置回滚。不要因旧审计清单提及已清理中间文件就误判源码或发布包损坏。

清理逐文件记录与正式文件前后哈希见`D:\1.05\workspace-cleanup-20261204`。实际删除99项，释放59.07GiB，保留57份符号；31个正式文件（含最新发布ZIP、18项交付文件及12项运行文件）前后SHA完全一致。删除阶段Git工作区状态一致。没有停启服务、构建或远程操作。不移动原目录，保持现有文档和脚本绝对路径有效。此次未清理旧分包/原配置：是否仍有现服依赖不能仅凭目录时间判断。

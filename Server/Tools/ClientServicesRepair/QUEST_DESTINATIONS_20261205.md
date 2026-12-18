# 到达地点任务与任务传送统一补修（2026-12-05）

2026-12-07续修：1645沃玛教主(五)原来把剧情区域中心当5格会面点，离实际虾老大21.07格，站在NPC旁反而不满足。现只将该规则对齐真实6793/147刷新点并PHX投影，保留其他规则与所有任务条件，详[码头会面修复](QUEST1645_MEETING_20261207.md)。

分支codex/ws-sync-105不变。保留已有源码及上一轮奔雷兽/宠物模式/战具/三爷修复，远程未操作。用户要求自行游戏验收，本轮未运行WS探针、未创建角色、未操作玩家任务数据。

## 根因与行为

原CRole每秒循环只硬编码1564沃玛入口，其余地点任务依赖另一版区域/客户端触发；任务传送侧只支持NPC索引，面积/采集/怪物组等目标会回退到接任务NPC，且219条旧索引与当前客户端222条可用传送不一致。

从当前WS客户端GlobalMapsInfos.upk静态解析NaviPointInfoList及QuestVolumeInfoList，按quest.txt导航名字和地图精确匹配，取真实客户端引导点；转换旧世界cm为native cm，使用实际PHX修正地面高度。无新客户端资源补丁，无Shipping/DLL/协议和存档布局改动。解析器为项目已有UELib工具；没有REA运行会话或GUI验证。

新增专用ws_quest_locations.txt，222个有客户端资格的任务传送，费用/数量逐项保持；91条使用明确Nav/区域点，其余按实际NPC模板及对应地图。不会把无NPC的地点任务发回接取NPC，也不再用接取地图覆盖描述中明确的交付地图。NPC未刷新、场景未就绪、私人副本不属于本人或无有效落脚点时保留拒绝，不向任意坐标传送、不额外免费开放任务。

同类到达任务11个：1454 苏醒(十一)、1481 复仇(一)、1522 矿洞危机(九)、1524 僵尸矿洞(二)、1564 新仇旧恨(二)、1602 新仇旧恨(五)、1645 沃玛教主(五)、1654 决战(三)、1680 出生入死(二)、1684 出生入死(六)、1801 生死轮回(二)。

按当前地图建立一次索引，每秒只检查本图触发点。必须已接受、同地图、在5格半径内并位于对应高度层；调用原CanComplete与Complete，保留材料、等级、背包、剧情脚本、奖励与保存链。完成应答后按AutoStartNextID正常资格接下一个任务，避免链条卡住；仅已完成任务不重复发奖。CanComplete也加入位置门槛，客户端不能从远处直接提交这些地点任务。1564保留用户已认可的592/782老兵附近XY，不搬NPC；地面高度按实际PHX投影。

## 数据与构建证据

- 当前客户端quest/quest_fast业务字段比对仅有五个不属于本次传送集合的FinishNpcNew差异，详profile-audit.json；未混用fast表覆盖普通表。
- 222条费用核对一致；新增覆盖原索引缺失1524、1680、1723；地图全部明确。91个固定目的地均有附近可落脚地面，不是游戏内传送成功证明。
- 原索引工具5项单测通过；role.cpp、quest_list.cpp、quest_handler.cpp生产Release参数编译与完整GS隔离链接成功。只从最新完整gameworld-current.lib替换三个对象，上一轮item_bag等均保留。
- GS：`cc084522f9ca0a083cd319955d9afe4c7fb53e126908d6ce2f0a276413ca8b59`。
- 新索引：`543292d86c4df5ed5ec5c94a127288897e03f23e73ba93a359f2aafcc1a82d48`。
- 本地正常保存/备份替换两文件后启动READY，其他commonconfig/globalconfig、Gate、Manage和客户端保持，详deployment.json。

旧ws_quest_teleports.txt及runtime/reference/quest.txt保持原字节，仍供启动器来源校验和旧版本回退；新C++优先读取本次专用坐标索引。审计目录中额外生成的新版旧格式ws_quest_teleports.txt只是对比候选，未部署，不能单独拿它覆盖旧runtime/reference校验来源。

## 后续维护与验收

构建工具：Server/Tools/WsSettingsSync/ws_quest_locations.py；输入当前客户端quest.txt、原生quest.txt、quest_navigation_catalog.json及当前commonconfig场景物理。导航catalog记录来源GlobalMapsInfos SHA，客户端地图包更新后需重新提取，不能凭任务名称猜坐标。配置/物理变动后重新生成专用索引，并随GS正常重启加载。

源坐标提取、配置清点和可落脚地面只算静态证据。实际到达自动完成、后续任务出现、每条传送的客户端位置及扣卷由用户验收。测试重点1684死亡峡谷六层毒液池祭祀场，同时保留已验收沃玛入口行为。不重复其他已通过矩阵。

统一候选D:/1.05/releases/Assist-Safe-Scheduling-20261205已补GS和新坐标索引、更新manifest。本轮不提供远程替换步骤，等用户统一发布指令。

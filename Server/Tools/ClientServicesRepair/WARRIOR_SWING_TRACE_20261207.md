# 战士重复挥刀：客户端预播修正与本地联调日志

当前分支codex/ws-sync-105，基线d3943033。用户反馈攻杀、烈火前后仍有连续出刀，要求检查其他战士技能，安装日志并启动本地服后由用户测试。远程服务器不操作。

## 证据与本轮修正

已有客户端接收日志中，实际1430/1431/1433攻击准备通知约间隔0.9～1秒，同serial还可见10320/10360等子特效通知。子特效通知本身不证明多结算一刀，不能直接删除，否则丢失粒子表现。原生AbilityProcessor.cpp的OnRecvPrepareSpell明确区分bClientPlayFirst：预播技能只更新相同技能ID/角色/serial的节点；非预播技能由服务端通知创建节点。1030为true、1430为false，实际替换后节点ID不同，存在“先本地普攻、再服务端替换刀”的重复动作路径。前轮只限制服务端开始间隔，无法覆盖这种客户端预播表现。

本轮核对11个包中的37个普攻/替换刀及铭文变体，统一bClientPlayFirst=false。6个包共15个显式Bool值从true改为false：1030、1033、1036、1038、1043、1051包。1032、1034、1042、1049、1050包原本已经关闭预播，保留全部字节。覆盖1030、1430..1437、1450/1451；不改狮子吼、野蛮、辅助Buff，也不擅自改变独立主动技能。

不修改攻击间隔、准备/硬直、伤害、命中、CD、铭文效果或动画/粒子组件。所有导出偏移与长度、名字/导入/导出表保持；只有目标Bool值变更，重建合法未压缩头，重新解析并验证加密往返。生成工具Client/Tools/WsWarriorAuthoritativeAttack；此为客户端资源配置检查，没有声称反编译Shipping或游戏GUI已通过。

## 日志与部署边界

- 客户端DLL保留原有逻辑，只将战士只读追踪预算从640扩到12000，记录解密后94/95/96/97/98/99/108与队列/等待状态。保留原INI，仅显式启用WarriorAttackTrace=1。日志为实际客户端Binaries/Win64/ws_105_visual_patch.log。
- GS增加[WarriorSwing]定向日志：请求、接受以及出站94/95/96；含角色ID、技能、serial、目标ID、世界帧、当前施法、移动状态及准备/硬直帧。不写账号、聊天、口令或背包。
- 服务端日志默认关闭，仅本地commonconfig/setting/ws_warrior_attack_trace.enable存在时启用，当前进程最多20000条。移除标记并下次正常重启GS可关闭，不需要改远程配置。
- 三个world源Release编译、最新user-feedback完整库精确替换role/char_spell/spell_handler对象后隔离GS链接；客户端日志DLL构建成功。未更换Gate/Manage或玩法配置，全部前批修复保留。
- 用户确认退出后备份部署本地GS、6个UPK、DLL和INI。Client/Patches/WS-20261207-Warrior留存7个实际客户端文件与清单。v4发布包尚未包含本次联调修正，不把旧包当本轮结果。

证据D:/1.05/compat-audit-20261207/warrior-swing-trace，含client-candidate/manifest.json、编译/链接日志、deployment.json、start.log与后续ready.json。后续完整库基线gameworld-warrior-trace.lib。启动就绪仅证明本地可登录，动作连贯性仍待用户复现；当前gui_verified=false。

## 用户复现后读取

分别持续点目标、Shift+左键空挥，观察普攻→自然攻杀→普攻、准备烈火后的一刀，再检查刺杀/半月/爆炎/雷霆。每段10～15秒即可，不要求重跑全部旧技能矩阵。按角色ID/serial关联客户端94/96/99与GS request/accepted/wire事件；区分真正新请求/新结算与同次粒子通知。若仍复现，保留本次失败证据继续定位，不把包检查或服务READY称为问题已完全解决。

本地启动已完成：GS15764、Gate24756、Manage16476，GS日志all servers are ready；WS10.0.144.46:18701。新GS SHA256 0c4a3d5ac02dc829d9675cd7df7ef0f32306afc5852027850ad1af76d22156ea，客户端DLL f8106d03039f50c529decb921d8f9ff7058052eda91c02aef80a2e6aa8a0dbff。未启动游戏代替用户测试，等待复现。

用户随后反馈本地未再复现连刀。本次记录为用户自测反馈，没有将37个变体全部标为GUI通过。

# 瞬回药、称号同步、至尊免持久与魔虫费用

分支codex/ws-sync-105，保留d3943033之后用户反馈未再复现的战士预播修正和定向日志。远程服务器不动。本轮本地正常Guard保存停服、备份部署并重新启动，最终状态见本目录对应审计ready.json；游戏画面与玩家操作由用户验收。

## 修改范围

1. 太阳水351、强效太阳水352、疗伤药353、万年雪霜354：源表/运行表/实际客户端item及item_fast四个profile均将Dur改为1、SelfCoolDown改为1000、GroupCoolDown改为103-1000;。保留DURTYPE_STACK作为数量字段语义，但容量1即不合堆；四种药共用1秒冷却，换药也不能绕过。其余物品及药效不改。
2. 最终发布版将errItemNotReady静默拒绝：不再显示“还不能使用该物品”或原错误“建筑等级不足”，1000毫秒冷却仍保留。该最后修改仅生成发布GS，未重启本地或重复验证。
3. 称号维护后不显示：原角色数据已有称号Save/Load，但DoSyncTitle未被调用且Gate缺少完整称号列表24业务。现在进入rsPlaying后首次Tick清理已过期称号并同步全部列表和当前佩戴；Gate严格检查6+5×数量、重复ID及实际帧长度。按参考服将原生剩余秒数转换为WS剩余分钟（列表24及新增213一致），永久FFFFFFFF保留。147等大于127的编号按无符号字节保留。
4. 原Tick在没有至尊状态时无条件删除147称号，现仅确实发生至尊到期时主动删除其称号，其他有效称号交原绝对期限管理。不会根据一个称号凭空授予付费特权，也不重置已存到期时间；数据库中已经缺失且没有有效特权凭据的历史权益不凭空恢复。
5. 至尊免持久：_LoseDur在任何扣减前检查当前类型7与Active(真实世界时间)，只保护主人身上CONSLOT_EQUIPPED普通装备；战具OFFHAND、回复槽6、包裹物品、药品和英雄装备保持原消耗。到期时即使Tick尚未执行也恢复掉持久。不会修复本来已损坏的装备，也不改武器升级/修理规则。
6. 魔虫窟6167_MoChongKu：进入费统一500000金币，菜单直接说明50万，检查和实际扣费同一常量，检查SubMoney返回值。金币不足明确提示，原每天一次及活动兑换保留；不改其他NPC传送。
7. 祝福油原“Blessing Oil node-[N]”改为“祝福油累计使用次数：N次”，保留原保底计数、清零及概率逻辑。这不是新建终身统计字段。

## 数量安全及验证

已有大堆叠保留原有数量，不批量改写玩家物品或在包裹满时拆散、丢弃。_MoveItem新增模板容量>1、目标数量未满的合并准入，避免旧大堆叠在新上限1下算出负数转移量；新发放和正常合并受单件上限约束，旧堆叠可按既有拆分操作逐件处理。

五个生产源Release编译成功，最新warrior-swing-trace完整库精确替换role/item_bag/message_handler/ws_privilege_runtime四对象，隔离GS/Gate链接通过；不重新构建无关共享库或修改存档布局/消息CRC。新增称号检查后1335项Gate协议检查通过；生产免持久准入提取及实际特权State保存/加载/过期98项通过；真实Lua入口回调在隔离Lua状态中对499999/500000金币、一次性扣费、每日限制及提示5案通过。三份Lua解析及四表四药字段/编码往返核对通过。

这些是协议、离线方法和配置检查，不冒称真实角色维护重登或GUI全部验收。客户端仅更新item.txt/item_fast.txt；战士6UPK和日志DLL保持上轮版本。Gate/GS需一并更新，Manage不变。Client/Patches/WS-20261207-Potions留存2客户端文件及清单；v4旧包未包含本轮或前轮战士本地修正，统一发布需另整理。

证据D:/1.05/compat-audit-20261207/potions-privilege：potions.json、compile.log、bag-final.log、link.log、final-link.log、privilege-test.log、lua-test.log、deployment.json、stop.log、start.log及ready.json。后续完整库基线gameworld-potions-privilege.lib。

本地最终READY：GS24740/Gate19012/Manage8420，WS10.0.144.46:18701。加载期间一次Guard超时后已自动重连，当前status ready=true。GS 65456f4e6be268b72fa62fe2990e6cab82bb607a0e414d1e57e397efcf43f1fa，Gate 70014b750e73abb80b7090d160b4db5ace2c9628d1f0152ba331a7610f8c680c。未代替用户进行GUI验收。

后续提交Git时需显式纳入被忽略的6167_MoChongKu/main.lua、main.uh及Client/Patches/WS-20261207-Potions两表；前轮Client/Tools/WsWarriorAuthoritativeAttack、WarriorAttackTrace.h和WS-20261207-Warrior补丁也需保留，不能仅依赖git add -A。

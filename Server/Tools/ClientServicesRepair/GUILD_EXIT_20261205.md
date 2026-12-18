# 退出、解散行会与成员归属清理（2026-12-05）

当前分支 `codex/ws-sync-105`。用户明确授权本地部署，游戏内验收由用户负责；远程服务器、真实玩家物品及行会数据没有被手工修改。

## D盘恢复核查

恢复后检查 ws_guild_protocol.h、ms_guild.cpp、test_ws_guild_protocol.cpp：UTF-8解码正常，无NUL，文件尾完整。中断前报告成功的退出/解散协议修改没有保留下来，头文件仍是上一轮完整版本，因此重新按精确锚点应用一次；未覆盖其他行会捐款、福利和既有协议代码。原字节、长度、SHA记录在 `compat-audit-20261205/guild-exit/recovery-check.json` 及对应 `.before` 备份，最终编译进一步验证文件可用。

## 请求与界面反馈

新增Gate适配：WS177（2字节）到原生 c2m_guild_role_leave，WS561（2字节）到 c2m_disband_guild。请求不携带任意目标行会ID，Manage根据认证角色自身归属处理，不能借此解散别人的行会。

新增回包适配：解散通知597（2字节）、本人退出应答602（3字节，主动/被动类型保持），以及解除外交关系610（7字节）。上一轮594成员删除、223角色归属变化、583名字缓存应答均保持。

普通成员退出继续使用 LeaveGuild/_LeaveGuild：删除Manage成员记录及SQL成员记录，通知GS清除角色GuildID，广播头顶行会名清除，向退出者发退出应答。原会长不能把仍有成员的行会遗留成无会长状态，需传位后退出或直接使用解散按钮。

## 会长解散与全员清理

保留真实会长权限校验，移除旧“行会等级必须低于3级”限制。外交关系不再成为永久阻挡：先保存盟友/敌对ID快照，再调用现有Mgr DelAlliance/DelEnemy双向清理，写入关联行会持久数据并广播到GS。避免边删边遍历导致漏清。

解散通知邮件模板缺失、邮件发送失败或排行榜节点不存在属于通知/展示问题，不能再阻止已授权的解散。原生 DestroyGuild/Destory 流程继续负责：

- 所有Manage内存中的成员角色：GuildID清零，包含在线及已缓存的离线角色。
- SQL：按GuildID删除整个 guild_member 关系集合，不依赖玩家是否在线或是否加载到内存；未缓存的离线成员也包括在内。行会本身沿原删除流程处理。
- 所有GS：原生 CGSGuild::Destory 遍历在线成员清零角色GuildID，并发送223附近广播；处在行会属地的成员走原返回位置流程。
- 客户端：原生Manage广播的597令全部在线成员退出当前行会界面状态；行会列表、GS行会对象和成员缓存沿原流程移除。

另修复原Destory仓库遍历中模板ID小于99时直接continue而不推进迭代器的死循环，防止遗留异常仓库记录卡住解散。没有主动操作或清理真实行会仓库；只有玩家在游戏中确认解散后才执行既有销毁业务。

上述数据库写入使用原异步SQL链路，本轮没有手工执行SQL，也未冒充真实数据库重登或任意断电原子性验收。

## 构建、部署和验证边界

完整Gate生产路由/客户端长度表检查141项通过，含177/561请求和597/602回包；保留之前捐款、列表、福利等协议检查。提取实际生产解散入口、Manage成员清理段和GS清理方法进行7项隔离检查，通过非会长无副作用拒绝、无通知模板/排行节点的会长解散、外交关系删除、在线/缓存离线归属清零、SQL全成员删除参数、GS清名/属地返回及重复清理边界。

只增量编译 ws_protocol.cpp 和 guild/ms_guild.cpp，隔离链接Gate、Manage；后者保留上一轮 ms_guild_handler 的分页/字段修正。GS保持 `de09bf94c77522ba8840d6ea96022e09aa68aa2fd1bb5bdf90799766e43bd495`，所有配置、客户端及之前福利/任务/铭文修复保持。

- Gate SHA：`2a506f1ebdb679848c30e5283913952869694d60e0dd2ed72456f61c2ad358ac`
- Manage SHA：`85f34aaba6a3a0fe52eaf397f2b08c7e66f8d77df6abb80179b88e6c60dafd72`
- 审计/备份：`D:/1.05/compat-audit-20261205/guild-exit`，含build/link/deploy日志、deployment.json、HANDOFF.json及恢复检查。

本地最终已READY：GS19124/Gate13876/Manage9576。掉盘后的初次正常停服因Guard丢失拒绝、恢复后因认证残留超时，日志保留；随后仅用验证本区身份的正常Ctrl+C关闭残留，正常关库后干净启动，未强杀。最终证据为deployment.json及deploy-final.log。无联机新账号测试，`gameplay_tests_performed=false`、`gui_verified=false`。用户需验收普通成员退出、会长解散后所有在线角色清名，以及原离线成员上线后不再属于该行会。无需客户端文件替换。

统一候选 `D:/1.05/releases/Assist-Safe-Scheduling-20261205` 已更新Gate/Manage和manifest；远程不部署。后续Gate/Manage链接用本目录gate-link.rsp/manage-link.rsp；GS库仍使用guild-gifts/gameworld-guild-gifts.lib，不得退回旧版丢失前轮修复。

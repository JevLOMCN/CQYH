# 操作提示与系统邮件中文化（2026-12-07）

保持codex/ws-sync-105与5530527a后全部改动。本地离线备份替换GS、Manage、item/main.lua、mail_template.txt，服务保持关闭，远程服务器、数据库和玩家物品未动；没有游戏GUI或真实联机验收。

- 等级不足丢弃：保留DeleteItem原等级校验与拒绝结果，仅将errRoleLowLevel转为自己可见的“等级不足无法操作”，不再发送客户端含义不一致的旧错误提示。
- 祝福油：IncreaseWeaponLuck和SetWeaponLuck按前后真实幸运值报告成功、未生效或幸运下降，以及“当前武器幸运+N”（负数如实显示）。不改成功率、保底节点、消耗和属性；普通/高级油原英文公告同步中文化。幸运值与三爷强化等级是两个独立概念。
- 三爷：总强化点数达到7，仍在扣钱/扣材料/托管武器之前拒绝，提示“已经+7无法继续升级”。使用已有不消费返回值，通知桥抑制其重复通用错误；没有把失败伪装为成功或发放升级确认。
- 邮件：213行模板中195行的主题/正文改为中文，保持模板ID、附件ID/数量及printf参数顺序类型不变，保留客户端本地化标记。GMM购买、出售、退款及已知兑换回退硬编码正文和标题也中文化，三个系统邮件创建入口处理，不处理玩家写信入口。
- GMM防重复：历史英文订单标题与新中文标题按同一订单编号精确匹配，不因翻译重复发物或退款；不同编号仍不相等。未直接修改数据库中已经生成的旧邮件，旧邮件正文保持原样。

Release四源增量编译与GS/Manage隔离链接成功；以最新physical-cadence完整库精确替换item_bag/message_handler对象，保留物理攻击节拍和全部前批技能/坐骑/武器改动。Manage以当前本地同SHA的guild-manage链接清单为基线，仅替换mail_mgr/ws_gmm对象。最终库无重复对象，无LNK4006/2005。

139项聚焦原生提示/幸运前后值/订单新旧标题匹配检查通过；邮件列数、UTF-8长度、奖励与格式占位符一致；Lua私有去BOM副本解析通过。未重跑已通过的旧玩法矩阵。证据D:/1.05/compat-audit-20261207/user-feedback（deployment.json、mail-checks.json、test.log、compile.log、mail-final.log及link.log）。

最新完整库基线gameworld-user-feedback.lib。发布必须包含新Manage和mail_template.txt，不能只换GS；无需新客户端补丁。用户游戏内验收仍待进行。

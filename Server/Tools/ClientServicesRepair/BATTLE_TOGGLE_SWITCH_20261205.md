# 2026-12-05 自动战斗开关、设置确认与无动作/无效快捷键补修

同分支codex/ws-sync-105。继承龙枪、七职业客户端调度、手动接管及无怪巡游等全部最新修改；本轮仅GS，无客户端/配置修改，无远程操作。用户补充：挂机中设置辅助后确定、连续按尚不能使用的快捷键，也会反复闪动卡顿。未把问题仅归于致残毒药。

## 修正的路径

- StopWalking原来只要b.walking且CMS_MOVE便Stand(FALSE)。Stand会对齐当前已提交的网格终点并广播停止；本轮在移动计时器尚未到达时，改用既有YieldMovePath仅撤未来步、保留位置/剩余步时长，已结束的步才正常Stand。覆盖关闭挂机、无效目标撤回、重新配置等所有该辅助函数调用方。
- ConfigureBattle的265/269开启请求原来每次StopWalking后重置整个WsBattle。现在同场景已开启时只应用选项并确认开启状态，保留锚点、锁定目标、路径、排队请求及手动接管归属。重新开启只等待已发出的手动/自动移动尾步完成，不提前转向或拉回旧路径。确实关闭时仍清目标/队列并同步关闭，不改变正常开关功能。
- OnCastSwitchSpell原来先QueueBattleSpell再识别技能，四个已实现非抢占的刺客开关也会先被ReadyToAct停步。本轮先验证已学技能，致残毒药1533、冷酷1538、献祭1545、魔刃天旋1547直接走既有rogue_instant::Cast；其他原生switch且PrepareMin/Max及HardTime均0的技能也不抢移动所有权，走原CastInstantSpell。真正有准备/恢复的自用技能仍排队等动作边界。没有改技能消耗、冷却、铭文、CC或强制打断规则。
- QueueBattleSpell新增无移动副作用的早期检查：不存在的技能、原生冷却未就绪、锁定对象缺失/跨场景及不允许的死亡目标直接回原错误，不先停步。排队后在ReadyToAct前再次检查。公开只读包装调用原_CheckSpellCoolDown，含龙枪次数技能原判据；追魂召回及幻影换位保留原特殊冷却/目标路径，妖师3200无目标强制近战不被误拒。其他资源与条件仍由原处理器正式校验，不把这批前检冒称完整技能可用性预演。

## 验证与边界

两个生产源Release实际编译并从最新gameworld-spear.lib只替换对应对象、完整隔离链接GS。生产ConfigureBattle/StopWalking提取夹具实际执行：重复265/269各20次、修改范围不清目标/锚点/路径/技能队列、未来步中30次开关不发Stand且保留MoveTimer、关闭后重新开启等待尾步、普通结束步仍正常Stand；真实seamless判据覆盖零动作开关/800ms恢复/500ms准备/active区别。

生产BattleCastReadiness提取夹具实际执行100轮缺技能/冷却/无目标检查，角色x/y/移动状态/计时器均不改；死亡、跨场景、合法尸体目标、追魂/幻影冷却例外、妖师无目标强制近战均覆盖。静态断言刺客瞬时分支在队列之前，排队前检在ReadyToAct之前。未重复旧技能矩阵，没有真实WS/GUI验证，用户负责重现确认，gui_verified=false。

本地正常备份部署记录deployment-final.json包含完整配置/Gate/Manage保留SHA；客户端继续使用已安装4D006678 DLL、龙枪两UPK及七职业GamePlayData，不再要求退出替换。候选GS SHA256 `ee572abaf91cec020914d43815db92350af889c32f72056938b065327dfef208`。部署结果以该JSON及WS_CURRENT_PROGRESS最新段为准；统一候选Assist-Safe-Scheduling-20261205随后镜像。

位置校验OnUpdatePos/ForceSyncPos未禁用或放宽，不以取消权威位置纠正掩盖问题。本轮定位并修正明确的服务器重置/排队路径；尚未用画面证明用户补充的所有按键都已消除抖动。

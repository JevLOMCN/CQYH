# 龙裔霸主冰系伤害参数修正（2026-12-07）

分支codex/ws-sync-105，保留本次三爷五属性、城市NPC、碧橙及此前坐骑/自动战斗全部改动。用户确认坐骑为龙裔霸主38；当前客户端配置中其魂技能为45948、说明为极峰冰嚎，本次处理用户所述“冰封天下”无伤害的该坐骑反击路径，不把它改成上古青龙的下马范围技。

## 确认断点

生产`CSpell::SetX`直接写`m_Param.m_nX[nIndex]`，索引从0开始。`mount_runtime.inc`共用Damage函数原写`SetX(1,amount)`和`SetX(4,signature)`，但ExtendedOutgoing读取`m_nX[0]`伤害及`m_nX[3]`标记。因此真实调用的伤害/标记落错位置，无法进入坐骑专用定额伤害路径，结果依赖继承模板的普通攻击数值，可能无伤害。

现只改调用方为`SetX(0,amount)`、`SetX(3,signature)`，不改全局SetX语义。共用Ground组装也存在同一偏移，配套改为X[0]=伤害、X[1]=地面场ID、X[3]=标记，避免火径/泽国继续错读参数。没有新增表、MDF或客户端文件。

保持`ws_mount_effects.txt`的原可调值：ice_retaliate_damage=20、ice_retaliate_cooldown_ms=20000，减速6秒；目标合法性/主人攻击模式/场景/死亡检查及反击不再触发反击的保护不变。这些默认值原已标注为重建数值，不冒称原版平衡。

## 构建与检查

仅重编mount_effects.cpp（包含mount_runtime.inc），从最新gameworld-weapon-five完整库移除旧mount_effects对象，加入新对象，隔离链接GS。第一次归档用混合路径未精确移除旧对象，出现LNK4006，未部署；已按lib /LIST实际完整成员名重做移除，最终库中仅有一个20261207新对象，最终链接无重复定义警告。失败日志保留，不将首次链接当有效候选。

56项原生产SetX、Damage组装及ExtendedOutgoing处理器提取检查通过，覆盖0/1/8/20/300/INT_MAX、目标死亡/非敌对/跨图/施法失败/模板缺失、负值钳制及地面场参数；同一组断言用旧写法在第4项失败，证明能捕捉本次偏移。内存调用夹具不等于真实玩家HP/WS/GUI验收，游戏内由用户负责。

最终GS SHA256：`0f2d191d24517a36c657461d7472d5bf8a6a3ebe55fc7b8daa99a79fafb8492a`。

仅本地GS已备份替换，Gate/Manage/全部配置/客户端未变，服务仍关闭。远程服务器和玩家数据未操作。

证据：`D:/1.05/compat-audit-20261207/dragon-ice`的params.log、params-source.json、link-final.log、members-final.txt、deployment.json；后续GS链接须以该目录gameworld-dragon-ice.lib为完整基线。

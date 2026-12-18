# 三发散射飞箭：子技能准备通知补齐（2026-12-05）

用户验收：上一版“没有飞箭，其他正常”；本次本地GS更新后用户明确“我现在已经可以发出3只飞箭了”。基础三支飞箭已GUI通过，不再重复验证。四泾4目标/三刻3目标有WS证据，但不把基础画面验收扩大为各铭文GUI全通过。

## 根因与最小修正

上一版只给20450/20451..箭矢子技能发送96，没有先发送其94。客户端现有源码AbilityProcessor.cpp的OnRecvCastSpell，以技能ID+角色ID+动作serial查AbilityList；无实例直接return。OnRecvPrepareSpell负责创建并注册AbilityNode，准备CastComponentList和HitPoint。参考C#同样先由B01发送94，再由C01发送发射/扩展通知。UPK内FX_Archer_Missile和子箭组件实际存在，不是资源缺失。

只改ArcherScatter：每组子箭先锁定本组真实锚点，发送匹配子技能/动作serial/锚点的DoCharPrepareSpell，再沿原路径生成已有单个CBullet并发DoCharCastSpell。选敌、3/4上限、伤害、速度、资源/CD、其他技能、角色移动规则均保持；不重复创建伤害。源码仅char_modifier.cpp增加8行。没有修改Shipping、DLL、UPK、配置、Gate、Manage，其他职业保留。

## 部署与验证

当前分支codex/ws-sync-105。本地正常保存、备份、仅更新GS并启动READY；GS 2c83eb042580fe31b4c392ee2a9e9e069d86e5ba717b02f2a8a3f0964a2fe32f。deployment.json记录原a28bdfb..备份和其余配置/Gate/Manage的SHA守界，未操作远程。

真实自有角色基础/四泾/三刻各一次，均验证每组同serial子94先于96、各目标只有一条97，3/4/3目标、伤害与原延时保持，无错误。probe未重测已验收开关和自动标记。客户端源码证据保存在client-source-evidence.txt/client-evidence.json，明确是现有源码，不冒称Shipping反编译。最终live.json成功，用户随后确认三支飞箭可见。

证据compat-audit-20261205/archer-scatter-prepare：source.patch、compile/link日志、deployment.json、live.json、ACCEPTANCE.json。统一发布候选Assist-Safe-Scheduling-20261205只镜像最新GS，manifest的11文件SHA重新核对，保留其他修复和未验收边界，不将本次狭窄通过当作全发布包完成验收。

## 取消项

用户新增“击飞射击偶发持续后退”，后明确“问题可以不修改”。仅做只读源码/枚举检查，私有archer-push-stop输出不进发布；没有写入或部署击飞/移动相关修正，保持现状。不得把该项写为已修复/已验收。

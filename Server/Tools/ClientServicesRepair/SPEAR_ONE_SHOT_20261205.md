# 枪出如龙、凌云枪法一次攻击消耗（2026-12-05）

分支codex/ws-sync-105，保留原有修改。用户反馈准备Buff在对应攻击使用后仍在，可以重复强化攻击。运行配置中1602/1603/1604/1607的攻击在ExCast1=250ms发出，消耗/凌云落点逻辑却在OnCast（prepare=500ms）执行；在两个阶段之间中断会打出攻击但保留准备状态。

修复把原OnCast专用节点移动到OnExCast1，成功分支接原始扩展攻击103；OnCast清0避免后续重复执行，失败分支不出攻击。保持实际攻击时刻不变，不延长硬直、不改动作或通用施法。对应函数仍是spear::OnCast的原实现：1602/1607移除12080；1603/1604合法落点成功后移除12100/12101并执行原铭文场。无目标或不可达落点返回失败，保留未成功使用的准备状态且不生成该次攻击。

覆盖1602普通及r1/r2/r3、凌云1603/1604两斗气各普通及r1/r2/r3，另覆盖共享准备Buff的1607。共13行26单元格、13个各自独占MDF节点仅yes指针变更；18779节点数不变，所有旧伤害链和铭文OnHit/范围/伤害/冷却/BeforeEffect/AfterEffect保持。技能开启只添加准备状态，成功打出对应攻击才消耗；没有把常驻横扫开关改为一次。

工具Server/Tools/ClassSkillAudit/repair_spear_one_shot.py生成隔离候选和输入输出SHA，stage_spear_switches.py同时更新避免重建回退。仓库历史spell表不含完整运行绑定，本轮不整表覆盖它；统一发布候选使用实际最新运行基线，只修改上述13行。

checks.json：13条消耗-伤害链接/13条原伤害节点保留检查，逐分支依据生产分发表检查无条件子树回滚节点；同表其他行和MDF其他字节保持。非游戏联机或GUI验收，用户自行测试，不宣称全部玩法已通过。

本地正常保存停服、备份部署spell及MDF后READY；GS保持c0813133b319e6d073474c7e56aecf7409d72ca130b302ff41fbdd436b1a6c86，客户端/Gate/Manage及其他配置不变，含月灵修正。远程未动。
spell SHA256 4fa2e96cb7e10e173b5e06cb3585e7e9ba5e445457089080ebc436a5993f6cf3
MDF SHA256 70c394173a4a5fbb7c43b5c804b33df2e843bbf758df440dc3f8840ad6612f1c
统一候选Assist-Safe-Scheduling-20261205两文件及manifest同步。
证据目录：D:\1.05\compat-audit-20261205\spear-one-shot，包含原文件备份、staged/checks/deployment.json。

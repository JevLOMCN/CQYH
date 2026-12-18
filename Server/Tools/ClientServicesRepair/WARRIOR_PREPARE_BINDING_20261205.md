# 战士原生准备阶段绑定

## 2026-12-05 战士卡刀仍未GUI通过：原生准备入口编号绑定补修已本地替换

用户再次确认结束包改1030后仍卡，普通目标攻击也卡。新版TID8184日志明确：99已是1030/serial4，原生处理后controller+970仍1030，随后到超时才清零，故此前“99错配就是全部根因”判断被推翻。不能再把WS闭环模型等同原生客户端行为。

静态原生定位：WS94在D571E0解包后调用BB34F0；该函数先验证角色/实际技能模板，再在BB3626比较controller+970和实际准备技能，匹配才由BB362F清等待、BB3668设置技能自身恢复时间。99不负责这一步。实际普攻请求1030被服务端替换为1432/1430等，准备阶段比较失败，才是当前待解决的客户端适配断点。

本轮客户端WarriorPrepareBinding.h：仅主角色class0、真实casterID/当前pawn/controller一致、已存在已知近战普攻待办、收到合法范围的同链实际准备技能时，临时将待办编号绑定实际技能后原样调用BB34F0一次，所有10个实参不变。由原生完成角色/模板校验、等待释放和恢复计时。若原生拒绝且仍保留临时编号，恢复旧待办；不直接写0、不改恢复浮点、不改CD/资源/伤害或网络包。无待办、非战士、其他角色、辅助Buff、子特效都保持原生路径。严格固定Shipping哈希/入口签名，无法确认则不安装并日志提示。

已撤回上一轮失败的服务端“99改原请求ID”实验（role.cpp按原SHA守界恢复），正常备份恢复完整F2ADE8F原生GS；保留金钟罩、空地近战和单条后续攻击缓存。用户确认退出后本地DLL备份替换 08a4780fd4e21fc9e89bbedd30620e362488798d87f7aadba99ad1dc797759f0，INI/GamePlayData/技能资源保持。生产DLL编译、121组实际hook入参/绑定组合及原生拒绝恢复/其他职业/旁观者/辅助/子技/计时守界通过；未声称GUI通过。GS已READY，远程及龙枪未动。

统一候选已同步这一组本地文件并标release_acceptance_pending=true，尚待用户用Shift及目标攻击确认。本地保留有限只读日志，重点检查启动binding attached和实际nativePending=0；若显示skipped或restored=1不得当作生效。WarriorAttackTrace可在修复确认后关闭。证据compat-audit-20261205/warrior-prepare-binding（tests.log/client-deployment.json/deployment-final.json/failed-completion-experiment-repro.log）。

---


不要再只用99判断释放：需观察真实客户端准备函数处理后的待办和恢复时间。准备/执行/结束含义应以实际客户端处理器为准，脚本应保留GUI未验收边界。

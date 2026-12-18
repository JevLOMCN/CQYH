# 月灵飞弹与道士左键近战（2026-12-05）

分支codex/ws-sync-105；D盘恢复后重新生成配置候选，未覆盖已有修改。本地已备份部署并启动READY；客户端进程退出检查通过后替换DLL。远程未操作。

月灵6068/6069/6070：实际客户端Taoist_Summon的飞弹组件在HitPoint0；旧原生伤害在OnExCast1先执行，正常Cast无法带回锁定目标，客户端按朝向发弹。现在把原有18576/18577/18578节点移至OnCast，清OnExCast1及ExCastTime1。原生目标扫描、距离/速度延迟、伤害数值、冷却、UPK、MDF均保留；不是直接提前改血。三行九单元格变更，其他配置与三服务EXE哈希保持。

道士左键：原生选择器返回空时，仅在已确认鼠标命令入口补选本职业已学3000，仍执行原生可用性、目标敌友、距离及移动逻辑；有原生技能选择时优先保留。补齐按下/释放身份与空地/目标消失取消链，不自动换成远程技能，不影响其他职业选择。

客户端DLL 8fafed37303a94864cace27dd375f02377cf77c0707a2889bf2b1670d6af7920；spell d2b3880eb02ec099fd8b542923943a5e86a5467ebb22d2e51d298f7c0fab34ad。
当前服务端GS保持914f5e436af4d3675147b00dbde660b7f792393e5f19b6299044f720232994b1。

编译成功，3540项隔离策略/Thunk检查通过。恢复后核对DLL、源码时间及配置差异；未重复游戏测试。GUI和真实飞弹落点/伤害时序、道士近身点击连续普攻由用户验收，不能据构建标记玩法已通过。安全区宠物自动休息仍按用户要求保留。

候选统一更新到Assist-Safe-Scheduling-20261205两文件，manifest保留之前其他修复。仓库旧spell表月灵行未含重建MDF绑定，未用运行整表覆盖它；本次生成器stage_moon.py已改用OnCast，发布以统一候选的已部署运行表为准。
证据：D:\1.05\compat-audit-20261205\moon-projectile-taoist-melee，staged.json/deployment.json/client-deployment.json/build.log及替换前文件。

# 进场后已穿戴幻翼外形未显示：末尾同步顺序（v39）

2026-12-12 02:26:10已正常保存、备份仅替换本地GS并重新启动READY，进程{'manageserver': 21012, 'dbserver': 23232, 'gateserver': 11344, 'gameserver': 14828}。客户端登录器、Native/helper、Gate、PAK及配置保持，不操作远程服务器，不直接修改玩家物品/数据库。进场实际外形由用户验收。

用户反馈已有幻翼需点击面板中已激活项才显示。当前OnLoadFinish原本在AddRole后立即SyncWingInfo，后续仍会追加/恢复Aura、宠物、场景状态、技能、属性、血蓝和客户端变量。客户端记录也有完整翼状态应用后再应用attribute14的顺序。过早的附件同步可能被后续模型更新覆盖；不能简单把已有拥有记录当成未保存。

本轮将既有SyncWingInfo(FALSE)移至OnLoadFinish的最终属性/设置/复活信息之后，不增加周期重发、定时猜测、自动点击或假激活。保留原先“已Playing的重复成功回执直接返回”守界；首次登录、正常跨图/跳转的实际ready流程均使用真实保存的currentWing。SyncTo自己保真实equippedID、297显隐不回送本人和不发无关420的v38修正保留。

只重编message_handler对象，沿v38最新world归档和GS链接overlay隔离构建成功；本轮没有重跑已通过玩法矩阵或代做GUI。最新29安装SHA已核对，其他28文件保持。GS SHA256 `BD3F4822F4FF2D128CEB5E9D3BEF01B91D5B4BB73B24DBDC22FD07F6913C089C`。备份`D:\1.05\compat-audit-20261212\wing-entry\backup-20261212-022528`，候选`D:\1.05\compat-audit-20261212\wing-entry\gameserver64.exe`。

验收时重新启动当前本地登录器进入原有角色，先不点幻翼面板，查看已穿戴翅膀是否直接出现。未预先宣称GUI通过；如果仍需手动点击，应继续对照真实loader/Actor附件完成时序，不恢复显隐回环或无限重发。

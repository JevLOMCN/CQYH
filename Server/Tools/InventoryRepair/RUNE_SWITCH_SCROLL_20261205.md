# 铭文位切换神符91208

2026-12-05，保持`codex/ws-sync-105`。运行物品定义Script=RuneSlotSwitch，但该Lua入口缺失；新增精确91208处理，不改用户既有item/main.lua和物品表。

使用前检查当前装备主手武器是否已用200万金币解锁第二套铭文（带持久标记），职业、模板和神符剩余数量合法。无武器／未解锁返回errItemUnsatisfied，不扣物品、不新增冷却；条件判断在原道具冷却之前，避免未满足装备条件时错误报告冷却。

成功分支调用抽出的WsSwitchRunePreset共享逻辑，回滚旧套效果、交换两套铭文和进度、重套当前效果、清候选、同步武器及真实技能书，成功后才走原_OnUseItemSuccess扣一张并开启原60000ms间隔。神符不要求VIP或NPC，也不再扣金币；NPC切套仍先经原RuneService的NPC/VIP校验再调用同一切换核心，不放宽NPC接口。

只编译item_bag.cpp并从最新gameworld-rune-services.lib完整库替换其成员、隔离链接GS。Gate、配置、客户端、其他服务程序保持。直接包含生产RuneService及提取UseItem精确91208检查／消费分支的七职业事务测试通过：切换扣1张、无额外金币、无装备／未解锁不消费；原候选、解锁及NPC切套事务回归通过。

按用户要求游戏内自行验收，不新增联机角色或重复矩阵，gui_verified=false。已正常保存备份部署本地GS并READY，GS11036/Gate4824。证据`D:/1.05/compat-audit-20261205/rune-switch-scroll/deployment.json`、build.log/test.log。未操作远程或真实玩家物品，无需客户端文件替换。

后续完整GS链接基线改用同目录gameworld-rune-scroll.lib和gs-link.rsp；Gate继续rune-services/gate-link.rsp。务必保留前轮两套铭文标记兼容及三孔/灵石等数据修复。

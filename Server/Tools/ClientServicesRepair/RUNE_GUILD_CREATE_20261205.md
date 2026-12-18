# 2026-12-05 铭文中文提示与行会创建

保持codex/ws-sync-105。用户自行游戏内验收，本轮不创建角色、不发联机探针。只生产编译、正常保存备份部署本地GS/Gate；不修改客户端，不操作远程。

## 洗练提示

role.cpp::NotifyRole_RuneRootCount原写死Normal/Advanced Inscription Refine、Warrior/Mage/Taoist与times，Say发给自己。改为“【普通铭文洗练】【道士】累计洗练2次”等中文，高级同样处理；直接构造UTF-8消息，不依赖Windows ACP。计数、发送通道和洗练费用/随机池/材料均保持。

## 创建行会

Gate已有WS161变长包长度声明，缺业务转换。按参考服与原生头逐字段接入：WS161的4字节头、25字节行会名及不超过101字节的终止公告，转原生C2G_GUILD_CREATE；严格校验包长、字符串终止和长度，截断/非法包不投递。成功回包转WS584，角色行会标识转WS223，原生行会公告转WS588。

WS588是稀疏布局，不能把原生整体直接复制。转换行会基础字段、会长/创建人/公告、权限、前10条事记/结盟及64敌对、真实资源和成员；原生角色名25字节扩为WS32，成员45字节转52，禁言只取对应位。字符串按实际终止长度复制，零填充保留字段，避免复制未初始化余量。未映射的原生建筑/福利段不塞进未知WS字段，不把创建补链称为全部行会功能完成。

沿用GS→Manage→NameServer占名→GS再次确认扣料→Manage建会/成员/SQL的原生流程。没有直接改数据库、免费创建或在Gate伪造成功。现服guildconfig.lua仍为沃玛号角80002×1、金币200000、17级门槛；不擅自将参考服12级覆盖进本服。

## 构建与边界

仅私有编译role/ws_protocol对象，以当前完整Moon库和实际当前Gate完整链接输入为基线，保留此前道士/战魂/月灵、刺客、战士、弓手和社交修改。最初静态断言揭示原生成员名长25不同WS32，失败日志保留；最终改为逐字段转换后编译链接。source.patch、scope.json、build-tail.log、gate-final.log与deployment.json在compat-audit-20261205/rune-guild-create。游戏内创建、实际扣费和保存重登由用户验收，gui_verified=false、live_tests_run=false，不能写成已验证成功。

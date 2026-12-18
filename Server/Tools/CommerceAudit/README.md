## 2026-12-08 金币交易行新增修复

本服钱包买卖、真实五档行情/我的订单/成交记录与事务邮件交付已完成生产编译和本地部署，游戏内验收由用户执行，GUI=false，远程未动。详见 [金币交易行修复说明](GOLD_EXCHANGE_20261208.md)。下文12/1验收是GMM物品寄售/P商城/摆摊，不替代本次金币交易行验收。

## 2026-12-01 最新部署与真实WS验收

GMM、P商城、金币摆摊的本轮正常业务链已实际部署并通过自建账号WS验证，GUI=false。当前GS18644/Gate10840/Manage18576 READY，三EXE SHA及证据见 `D:/1.05/compat-audit-20261127/commerce-final-20261201/ACCEPTANCE.json`。不是仅候选/语法检查。

- P商城：658下发23条有效商品；购买两份21001正常扣元宝/交货，余额不足拒绝。原14行价格数量保留，新增9行采用参考服明确售价；缺模板/无权威售价条目继续隔离，未虚构商品。源码目录已按行镜像9新增及4条展示字段，备份repository-shop-mirror.json。
- GMM：正常元宝渠道登录/列表、12小时上架扣金币10000、撤单通过邮件返还原GUID；两买家并发只一方扣1000、另一方余额不变；买家领取原GUID/原数量；卖家净收入950、税50；重复领取不重复发放；买家正常保存重登余额/物品一致。证据gmm-final.json（success=true）。
- 满额保护：测试卖家被等级准备灌满600000元宝时，950附件被拒领，附件保留、未假报成功。实际日志balance=600000 limit=600000。gmm-live4.json是这项边界的失败主流程记录，不作为正常成交通过证据。
- 摆摊：真实合法PHX区域；准备/上架/撤回/开摊、500万部分购买一件、卖方475万、税25万、剩余两件、错误stamp拒绝、收摊撤回关闭均通过stall-live.json。真实只覆盖5%区域；10%/20%及算术边界有静态验证，没有追加区域矩阵。

本轮实际修复GMM转发校验：Manage OnGTClientMsg将packet指向内部头之后，但size仍含T2M_CLIENT_MSG；专用850处理器现在先减去内部头再校验业务信封，避免静默丢弃614等请求。两消息尺寸表850=-1，CRC常量仍2730706173，未关校验。Gate启动开关已通过launcher.json commerce_enabled=true持久化；control.py只对Gate设置环境，补丁runtime-commerce.patch；保留既有窗口显示偏好。分阶段部署备份deployment、deployment-envelope、deployment-mail均在上述目录。

边界：图形客户端菜单/商品图标未操作验收；商城背包满补发未专项实测；GMM超过现有64字节附件的物品在扣费前拒绝，防止截断属性；没有声称任意断电下跨GS/SQL/邮件的原子事务。至尊金币物品商行按用户允许继续暂缓。失败证据全部保留，没有反复执行已通过的职业/铭文矩阵。

---

以下为修复前审计/候选历史，不覆盖上面的最新验收状态。

﻿# 交易系统核查（2026-11-30）

## 结论

当前不能判定四套功能正常。已完成源码、实际客户端包/编辑器菜单、目录和一轮自建账号WS入口核查；真实上架、下架、买卖、到账与扣税未能进入业务层，不计通过。

| 功能 | 已核实断点 | 上下架/买卖/扣税状态 |
|---|---|---|
| 至尊商行（金币买卖玩家装备、道具） | 用户确认对应物品拍卖Auction。Manage有Auction搜索/上架/撤单/购买处理器及金币结算；实际GamePlayData没有Auction菜单项；旧客户端源码要求Auction位1，Gate的WS登录选项0x5e6e最低位为0，但两个profile的位语义尚需核对 | 客户端入口缺失；未进行真实订单与结算验收 |
| GMM（元宝物品寄售） | WS614登录、615查询、621我的寄售均被Gate明确忽略；缺独立元宝寄售业务映射，不能将金币Auction直接套用为元宝寄售 | 未进入上架、下架、购买或税额结算 |
| P道具商城 | WS599请求目录被忽略，无658目录回包；服务端real_money_shop14条、客户端普通64条/fast65条。普通缺60、fast缺61；共有4条Flag不同 | 显示入口失败；未进行成功购买、扣元宝/到账验收 |
| 摆摊 | WS103准备摆摊被Gate忽略，无156状态回包；原生CStall虽有上架/撤回/购买实现，WS未接入 | 未进入真实交易；隔离复现大额扣税32位溢出 |

## 实际WS证据

`D:\1.05\compat-audit-20261127\commerce-audit-20261130\live-entries.json`：一次性自建角色1198，103/599/614/615/621都没有对应目标回包、没有业务错误反馈；余额前后相同，随后查询自己外观仍成功，证明连接活着。15:54:59–15:55:02的Gate15556日志对五个请求逐项记录 `needs business adapter; ignored`。测试约5秒后正常close，未发送上架/购买/撤单请求，不涉及真实角色192。

本轮短WS测试窗口已归还技能主任务；没有经济代码/配置部署，没有重启运行服。后续构建部署和联机必须继续协调独占窗口。

## GamePlayData.upk与编辑器

用户指定原包：`D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\CookedPC\MMOContent\05.Archetype\06.ManagerData\GamePlayData.upk`。使用既有位置替换解密到隔离目录，再按UE3版本894名称/导入/导出/带标记属性结构解析；887名称、282导出、455导入，根属性完整消费、零尾字节。REA命令行明确不支持UPK，此处是普通本地结构解析，不冒称REA反编译。

Mir3D Client Editor界面已独立观察到同样的菜单值。UI被用户同时操作后仅刷新观察，没有点击保存或替用户关闭会确认修改的对话框。

- 元宝寄售行父菜单MenuInfoList[5]：7级，HideInUI=false；Consign子项同样开放。
- GoldStore子项显示“金币交易行”，来源代码Send_AddOrder为金币/元宝订单兑换。它不是用户本次确认的金币物品Auction，不能拿它冒充至尊商行。
- 珍宝阁父/子项：7级、HideInUI=false，快捷键P。
- 未发现EMenuType_Auction或EMenuType_Child_Auction菜单条目；实际MMOGame.u中有这些枚举名和MMOUIAuction符号，但符号存在不证明功能已经可用。源码Panel_AuctionView名称为Auction。
- 源码CheckClientOption对Child_Auction要求CLIENT_OPTION_BIT_AUCTION=1；当前Gate登录设置默认0x5e6e，最低位未开。注意Gate明确标注该选项为WS参考profile、不是原生flags；旧源码位定义不能直接当成实际Shipping门控结论。此项仅为待核对线索，不据此直接加位或修改登录配置。
- 包在用户操作期间出现两字节新保存：技能精炼MenuInfoList[0].ChildList[2]等级40→99、隐藏false→true。已保留这一外部改动，没有覆盖。当前SHA702DEEAA363F05ABEDDBEAB1AE49F5CBA6BCDC4E8ADA3AA9C5AFA3FAFD7B8C62；此前解析快照SHA992C9BFCCA94234E1E036D74C23C2400637C8378E329C039A94D7E11EA5B4ACC。

恢复至尊入口需要配套正确Auction菜单、核实实际WS登录功能位、真实WS入/出站业务适配；不能仅将随身商店隐藏勾去掉就算完成。

## 税率与算术验证

运行配置gameworldconfig.lua：摆摊按区域500/1000/2000万分比（5%/10%/20%）；金币Auction成交税200万分比（2%），押金规则另有10%。C#参考GMM寄售为卖家收95%，不是当前C++已验收的实际元宝税率。

从生产CStall::BuyGood原样提取表达式 `(total_cost * tax + 9999) / 10000`，保持INT32并使用MSVC14.43 /Od在独立目录编译执行。成交5000000、税率500时，观测税额-179495，而64位正确结果250000；合法大额交易可溢出。日志tax-expression.log含小额对照与15项计算，不能称已做联机大额扣税。尚未修改/部署该表达式。

还发现商城购买先扣费再尝试发货的旧TODO，需要在修复阶段验证背包满、发货失败及退款一致性；本轮没有用真实账号试扣，也不判为已验收。

## 工具和证据

- audit_catalogs.py：只读客户端普通/fast与实际runtime目录比对，reference_packets记录参照包编号/字段来源。
- probe_entries.py：仅自建角色的只读入口请求，无有效买卖。
- inspect_gameplay.py：对已隔离解密并建立索引的UE3包读取菜单属性，不写原包。
- 证据根：`D:\1.05\compat-audit-20261127\commerce-audit-20261130`。source-audit.json、menu-switches.json、gameplay-external-save-diff.json、client-menu-symbols.json、live-entries.json、tax-expression.log。

分支codex/ws-sync-105，核查起点HEAD3e246654；既有脏修改全部保留。`editor_ui_observed=true`，`game_gui_verified=false`。本报告为缺陷核查结果，不是四套系统功能验收通过声明。

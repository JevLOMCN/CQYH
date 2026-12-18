# 城市传送等级与玛法游学者常驻修正

分支 `codex/ws-sync-105`。本地服务保持关闭，远程未操作；本轮为配置/脚本修正，没有重新编译GS/Gate，也不覆盖此前三爷五属性升级程序。

## 玛法通驿

实际链路为土城6528 / 通驿7119的AI → 6528/main.lua → main.uh行为树 → 选项24/25/26 → bfRoleTeleport → 跨图查询。原三个分支均硬编码50级，白日门菜单却显示40级；三张地图的MinPlayerLevel/MinPortalLevel同样为50。

现统一三层门槛：白日门102为40级（沿用当前菜单），苍月岛50为46级、魔龙城231为44级。修改行为树检查、城市菜单文字及两项地图准入值。保留目的地图、已有落点、高度、无城市传送费用，以及其他初级/高级区域选项；没有全局替换50级。

## 玛法游学者6493

实际专用AI6493的LiveTime已经是0，脚本default，走跑/扫描/游走均为0。故不能把本问题描述为已确认的定时寿命到期。

确认其服务端NPC行由客户端记录补成：Pattern=0（当前npc_pattern没有有效0号模板）、SpeciesType=0、Invincible=0。CNpc::SetTemplateData要求有效Pattern，且从该模板建立最大HP；最新本地GS启动日志也有该方法的m_pNpcPattern校验失败。现只修6493：Pattern=100（既有常驻NPC模板，catMaxHp=9999）、SpeciesType=2、Invincible=1、NeverBeHit=1、ImmunePassiveMove=1、CanbeThrown=0。保留Level99、AI6493/LiveTime0、天赋功能、模型、名称、坐标及SCN刷新点；不新增副本NPC，不修改客户端动画。

上游TalentAudit/stage_npc.py也补齐这些服务端必需字段，防止重新从客户端生成时又落成0。旧WorldServiceFix/stage_services.py同步新城市等级及scene门槛，防止旧生成器回退等级。

## 文件、检查与生效边界

已备份后将以下四份配置同时修到仓库与本地v2运行目录：

- `bin/commonconfig/script/newai/6528/main.uh`
- `bin/commonconfig/script/stringtable/stringtable.lh`
- `bin/commonconfig/setting/scene.txt`
- `bin/commonconfig/setting/npc.txt`

原编码保留：npc为UTF16、scene带UTF8 BOM；所有无关行原字节保持。8份文件SHA、修改行边界与列数检查通过，4份Lua候选解析通过。没有运行游戏验证，`ws_verified=false`、`gui_verified=false`，由用户进游戏验收。下一次正常启动本地服务加载生效；本轮没有启动/重启任何服务。

证据与备份：`D:/1.05/compat-audit-20261206/city-talent/deployment.json`、`checks.json`。已知日志证据：本地game_server_14652_2026_12_06_17_56_34_875.log第26990/26994行（不能把这两条日志直接断言为6493独占错误，具体6493缺Pattern由配置确认）。

# 新版攻略面板页签核查

2026-12-13 用户报告“攻略”面板底部显示“页签一、页签二、页签三”，点击没有响应。截图左栏的八个分类对应新版 `GrowUp` 面板。

## 客户端定义

- `menus.txt` 将攻略入口指向 `GrowUp`。`DefaultUI.ini` 和 `DefaultUIHD.ini` 将它绑定到 `MMOUIGrowUpPanel` 和 `UI_Achievement/Achievement.swf`。
- `VersionConfigCtrl.txt` 将绿色版攻略内容指向 `grow_up_green.txt`。表中的 `Tab` 值为 1 至 8，对应养成进度、提升等级、学习技能、获取装备、强化装备、能力提升、打宝挑战和装扮收集。每类配置 5 至 10 条，右栏使用原生滚动列表。`grow_up_rule.txt` 按章节和职业配置技能要求。
- 原生 UnrealScript 只为攻略声明了 `AsUpdateItemList(mainIdx)`、`AsCategroyItemClickGo(mainIdx, itemIdx)`，分别用于选择左侧分类和点击右侧条目的“前往”。向界面回填的两个事件分别更新分类和条目列表。
- `Achievement.swf` 内攻略模板的显示列表包含共用外框、背景和两组滚动列表与滚动条。攻略 AS3 按分类列表的 `INDEX_CHANGE` 和 `ITEM_CLICK` 处理交互。外框也只有背景、标题、拖动、关闭和帮助。该 SWF 中个人成就、公会成就页签的绑定独立定义。

## 处理结果

现有攻略按八个左侧分类和右侧滚动展示。没有找到与截图三枚页签对应的攻略内容、控件或回调。静态资源无法确定截图中这三个控件来自哪一层界面，保留现有攻略布局，未新增页签内容或修改登录器、客户端和服务端。核对了配置表、客户端类定义和 SWF 实际显示列表。本次未操作游戏界面。

隔离证据保存在 `D:\1.05\compat-audit-20261213\v55-guide\guide-footer-evidence.json`。核对对象为 `MMOGame/CookedPC/00042.pak` 中的 `MMOContent\08.UI\UI_Achievement.upk`，成员 SHA-256 为 `632C980A63972083397826E0DACFB72965F6E2DD161D54062ECF34A425D1DBA0`。

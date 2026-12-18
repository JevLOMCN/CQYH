# 新客户端NPC刷新候选

候选：`D:\1.05\compat-audit-20261211\new-features\world\npc-candidate-v2`。只准备文件，不操作本地／远程生命周期，不修改在线配置。主任务统一合并、构建和部署后，由用户验收显示与交互。

权威坐标来自当前客户端GlobalMapsInfo的 `NPCInfoList`，模板／模型／显隐字段来自实际导出 `npc.txt`。不是根据名字猜位置。GMI旧坐标转换到原生O2N后，读取当前runtime的PHX10对应落脚格及高度；不挪到附近任意可走点。存在地形冲突的6项不追加，保持明确原因。

1841个EACT_NPC点按地图／模板覆盖审计，共103个缺失组合。其余Boss、Monster、Toy、SceneObject、Doodad和玩家类型均不作为常驻服务NPC追加。本轮31点落入13张现有普通／分线地图；新增15个客户端已有模板、一个原生静态AI9700，合计15个部署文件（13 SCN、npc.txt、new_ai.txt）。新AI从真实6155行复制，显式ScriptName=default且实际脚本存在，寿命／自杀／巡逻／行走／攻击均关闭；没有从Server元数据取默认。

其余72项处理：已有auto=0条件点17、实际版本尚未确认的HideInVersion非零27、实例／事件地图6、缺原生地图5、隐藏系统NPC5、用户明确隐藏的盟重7119一项、地形冲突6、复用同名功能NPC2、无原生生命周期的0体积门／奖杯2、缺原生战场条件的旗帜传送1。详细列表见 `NPC_STATUS.md`／JSON；不把这些都误报成应常驻的缺点。保留鹏仔隐藏点、三爷6791、游学者6493及其他自定义记录，不重刷同名虾老大（已有6801／6803）。

新模板仅补显示身份与原生通用菜单条件。出现NPC不等于新增专属活动、任务、传送或商城业务已实现。尤其吾宝多9677和荀守仁8488的ShopID在现有原生shop表尚无对应商品组，需主任务商城逻辑另行接入，不宣称这些按钮已通过。

所有原NPC／AI表原字节完整保留，只尾追加。SCN只在单点块尾追加148字节记录并修计数／后续块偏移，其余旧记录、其他块和未知尾字节逐字节不变。528项独立校验通过，并用相同输入重放，15个文件SHA全部一致。没有GUI／真实实体联机验证，不能把静态检查写成画面验收。

重新生成（仅空候选目录）：

```powershell
& $python stage_world_npcs.py --output D:\1.05\compat-audit-20261211\new-features\world\npc-candidate-next
& $python verify_world_npcs.py D:\1.05\compat-audit-20261211\new-features\world\npc-candidate-next
```

`$python` 使用本机已验证解释器。部署前必须检查MANIFEST每个before_sha256仍等于当前runtime；若其他并行任务改了npc/new_ai/SCN，不能整表覆盖，应重新基于最终运行基线生成候选。部署只取MANIFEST列出的15个文件，第一份npc-candidate（36点）是已收紧的历史候选，不能误发布。

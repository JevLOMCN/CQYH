# 无双 Config → 1.05 setting 同步候选工具

从指定的无双客户端 Config 解密文本，对照服务端现有 schema，按列名和主键生成隔离的合并候选。**本工具不会部署候选，不会修改客户端、现有服务端 setting 或数据库。** 它解决数据基准和中文显示的第一步；不把同名字段视为已验证的游戏语义。

## 执行

Python 3.11+，仅标准库，不需要安装包。默认不读取工作目录配置，路径必须明确指定。

```powershell
python Server/Tools/WsSettingsSync/ws_settings_sync.py `
  --client-config 'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config' `
  --server-settings 'D:\1.05\1.05CQYH\CQYH\Server\NewServer\bin\commonconfig\setting' `
  --output 'D:\1.05\server-runtime-ws\settings-staging' `
  --keys 'D:\客户端加解密\keys\ws_pos_tables.bin'
```

可用 `--dll <当前客户端 by_rmlui_adapter.dll>` 代替 `--keys`。位置表算法与所给工具 `WushuangClientCrypto.cs` 和 `WushuangPosTables.cs` 一致：256×256 替换表，按文件字节位置取行。工具检查每行是否为排列；不打印或复制密钥。DLL 分支读取指定版本已知偏移，因此换版本必须重新验证，不能把旧偏移当成通用格式。

本次实际使用 `keys/ws_pos_tables.bin`，175 个 Config 均成功解码。恢复后的当前 `by_rmlui_adapter.dll` 在工具原固定偏移处**不是合法位置表**，已被本工具排列检查拒绝；不能对当前 DLL 盲用 `--dll`。这不影响已验证的独立 keys 文件分支，亦不意味着应修改客户端 DLL。

输出必须与两处输入目录互不包含。输出由调用者选择；应使用独立目录。

## 输出与编码

- `client-config-utf8/`：客户端 `.txt` 明文快照，统一为带 BOM 的 UTF-8，保留中文。仅供服务端适配审阅，不能直接回写加密客户端。
- `setting-candidates/`：以目标服务器列顺序输出的候选，维持原目标编码和 Unicode BOM。
- `sync-report.json`：逐表的输入/输出 SHA256、格式、键、缺失列、中文值数量、新 ID、重复键和阻塞原因。

CLI 返回 0 表示分析完整运行，**不表示所有表可以部署**。必须检查每张表的 `status`、`full_sync_blocked` 和 `requires_semantic_validation`。报告始终为 `deployed: false`，工具没有 `--apply` 开关。

## 合并边界

1. 精确匹配列名，不按列号拷贝。目标标记为 `Server` 的列即使客户端同名也保留；客户端没有的目标列保留。
2. 仅更新两边都有且键唯一可判定的行。客户端未包含的 native 行全部保留，以免删除 1.05 独有功能。
3. 客户端新增 ID 不自动添加；缺少服务端逻辑字段、引用、模型、技能节点或地图地形时，编造默认值会产生不可玩的数据。
4. 完全相同的源重复行可以折叠；同一键但内容不同的源记录不采用“最后一条覆盖”，而是保留 native 行并记录冲突。
5. 目标重复键仍按原数量和原顺序保留，并标记需核实。没有删除或合并历史数据。
6. 保留真实 ID 0，不凭第三行的 0 猜测它一定是默认值。计数可能包含表自身的默认记录，不能当成上线物品/技能数量。
7. 已明确的键：item=`ID`；spell=`Index`（包含符文变体，不能只用 SpellCommonAttribute.ID）；scene=`SceneID`；attribute=`AttributeID`；attributes1=`Class+Level`；attributes2=`Class+AttrName`。其余表的第一列只用于初筛候选，需确认正确复合键后才能部署。
8. 不检查全部枚举、跨表引用、Lua 后处理或运行时功能支持；所有候选都要求服务端载入与行为验证。名字正确并不代表装备/伤害/技能逻辑正确。

## 2026-11-27 当前真实运行结果

输入为用户恢复后的同名无双客户端目录。175 个 `.txt` 均成功产生解密快照；55 张生成合并候选，112 张为当前服务端没有同名 schema 的客户端表，4 个是非表文本，仅生成快照，4 张因缺键或 schema 差异阻塞。未修改原服务端文件。

| 表 | 已匹配目标行 | 候选变更单元格 | 仍需处理 |
|---|---:|---:|---|
| item | 1,948 | 9,111 | 2,108 个新增键未添加；4 个源冲突键未覆盖 |
| spell | 3,887 | 9,503 | 9 个新增 Index 未添加；还须核实技能节点和符文 |
| scene | 245 | 1,520 | 17 个新增地图键未添加；目标 ID 1 重复；地形另行验证 |
| attribute | 12,973 | 13,014 | 3,036 个新增键未添加；1 个源冲突键 |
| attributes1 | 541 | 434 | 所有当前键匹配；需七职业运行验收 |
| attributes2 | 215 | 0 | 85 个 native 独有键保留 |

物品 schema 是客户端 55 列、服务端 68 列；场景为 256 对 242 列，不能直接覆盖。职业数据实际在 `attributes1.txt` 与 `attributes2.txt`，并没有同名 `class.txt` 可简单复制。

4 张当前阻塞表：`circle_quest.txt`、`doodad_drop_data.txt`、`dungeon.txt`、`gamble.txt`。应新增明确的键与字段映射，不将它们忽略为“已全部同步”。

## 验证

```powershell
python -m unittest discover -s Server/Tools/WsSettingsSync -v
```

8 项测试覆盖：位置表跨 256 字节/64KiB 边界、服务器专用列保留、中文值、重复键冲突不覆盖、真实 ID 0、职业复合键、Unicode 编码/引号往返、输入目录不被写入和路径重叠拒绝，以及进图候选的身份核对/七职业公式保留。

进入部署前应在隔离运行目录载入候选，解决新增键和冲突，再做登录/创角/地图/技能/物品链路测试；不能将 `setting-candidates` 整目录当完整运行 setting 替换。

## 创角、进图阶段的保守 overlay

```powershell
python Server/Tools/WsSettingsSync/prepare_entry_settings.py `
  --client-plaintext 'D:\1.05\server-runtime-ws\settings-staging\client-config-utf8' `
  --native-setting 'D:\1.05\1.05CQYH\CQYH\Server\NewServer\bin\commonconfig\setting' `
  --output 'D:\1.05\server-runtime-ws\entry-settings-staging'
```

生成 `approved-entry-settings.json`、`entry-settings-diff.csv`、`scene-identity-comparison.json` 和 `setting/` 中的六个文件。**只复制本次 JSON 的 `approved_overlays` 中列明的文件**到完整 native setting 的隔离副本；不整目录覆盖，不把历史输出目录中的其它文件视为本次批准结果。

- item 与 item_armor：仅改 `Name`，前提是同 ID 的 Type/SubType 相同，装备还要求 SubSubType 相同。
- scene：仅改中文显示名/说明，前提是同 ID 的 ExportMapName 和 ConfigName 相同。不改地图资源路径、怪物刷新、传送或规则。
- spell：仅改描述/客户端技能名称，前提是同 Index 的技能 ID、职业和符文槽相同。不改伤害、施法或消耗。
- attribute：仅改 Tip，前提是 Key/Param1/Param2 相同。不改效果参数。
- attributes1：七职业 token、完整键集合、列顺序和有限数值检查全部通过，才生成全表基础数值候选。此项会改变基础属性，仍需实际七职业进图验收。
- attributes2：当前无双只有五职业公式，不生成覆盖。保留 native 的龙枪、妖师附加 85 行。

本轮出生地图 `scene142` 两边均为 `Mir_Pb03`，只存在中文“边界村”与英文名的显示差异；服务端 `.phx/.nav/.scn` 均存在。`newroleconfig.lua` 的六个装备模板 `99900001/99900100/99900199/99980113/99990113/89980113` 同时存在于两边 `item_armor.txt`，Type/SubType/SubSubType 一致。它们不是普通 `item.txt` 的物品 ID。

这份小范围 overlay 为进图验证准备，不代表全部 setting 已同步。源字段同名但语义未验证、未添加的新 ID、地图身份改变、属性效果参数改变、现有表重复与冲突，均继续保留在完整同步报告中等待专项处理。

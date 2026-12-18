# swven 新客户端全量配置迁移

目标客户端 C:/CQYH/swvenClassis；目标后端为本仓库 C++ 服，不是 Cursor 使用的其它参考服。用户已选择：保留现有服务端 AI、刷怪、Lua 和技能执行逻辑，全面对齐可证明兼容的新版数据。

**当前为离线迁移工具和候选，未覆盖运行目录，未完成全量可用验收，不可直接当发布包。** 当前边界及继续任务见 Documentation/WS_SWVEN_SETTINGS_MIGRATION_20261211.md。

## 工具链

1. ResourceExport：只读导出 359 个 Config 条目、索引 53 个 PAK，`--world` 另导出 MapsGlobalInfo 与 native scene 资源。复用已验证的六表资源加密组件，不混用旧无双位置密钥。XML 元数据保持原字节，PHX/SCN 按真实 tag/version 解密并分类。
2. audit_settings.py：逐文件、列、主键、行宽盘点。客户端 CSV 转义 TSV 与服务端 CTabFile 字面 TSV 分开解析，不能对两者使用同一个去引号规则。
3. stage_settings.py：保留输入，复制完整 setting 和 script 后做字段映射；不删服务端独有行，不用客户端空白或 Server 节点覆盖 native 执行图。复合键显式列出，冲突保留整条原生行。新增行只是候选，不意味着功能已实现。
4. validate_scalars.py：从实际 C++ READ_* 读取器恢复标量契约，回退多值/溢出的新记录，不把 `2326,2396` 当单个物品编号。
5. validate_references.py：对比基线，撤回新引入的无效引用，保留并单列基线原有引用问题；不将零个“新增坏引用”称为全服零缺陷。
6. stage_world.py：验证新 PHX/NAV 的格式和边界；保留原 SCN 刷怪、NPC、场景服务器点及 Lua。仅接受精确且唯一的地图文件名目录别名。
7. WorldExport + stage_portals.py：从新版 GlobalMapsInfos.upk 恢复地图/法阵身份及几何，保留旧入口记录，校验实际 PHX。不能按玩家附近选择门，不能放大距离或绕过地形。当前按 native 128 容量拒绝超量入口。
8. build_quest_metadata.py：从新版 GMI 重建 1008 个导航点、101 个任务区域，生成三类任务路由元数据。此轮不沿用旧客户端已硬编码的老兵坐标；不能匹配的目的地单列，不伪造为接任务坐标。

源码读写路径通过命令行传入。ResourceExport 构建机依赖 D:/login-dotnet8 已编译的 Core，WorldExport 依赖用户提供的 Mir3DEditor UELib；不包含原始密钥、不联网、不读写角色数据库。不同候选使用新输出目录。

## 当前离线结果

完整证据根目录：D:/1.05/compat-audit-20261211/swven-settings-full。

最终候选：alignment-v5/commonconfig。setting、script 和 scene 均有完整目录；这不是可直接部署目录，入口映射、启动索引、native 二进制版本仍需配套处理。

单元测试：`python -m unittest discover -s Server/Tools/SwvenSettingsSync -p test_sync.py -v`，9项通过。完整生效范围以最终差异清单为准，不能沿用剪枝前 alignment.json 的新增行统计。未进行新一轮 GUI 或线上行为验证。

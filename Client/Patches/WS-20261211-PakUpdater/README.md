# PAK 单文件更新源码改动

完整可构建工作源码：D:/login-dotnet8。source.patch 是相对此次修改前源码的十文件改动快照，不是独立工程。StormLib.dll 为当前编辑器使用的原生依赖，构建时放入 Wushuang.Launcher.Core/Resources/StormLib.dll。私有资源密钥仍使用构建机既有 SwvenAdapter/payload/keys/swven_multi_tables.bin，不包含在此资料内。

Native SceneBoundaryProvider.h 已同步主仓库；其它登录器改动以源码补丁保留，避免覆盖主仓库中用途不同的旧诊断 Launcher 工程。发布和验收记录见 Documentation/WS_SWVEN_PAK_UPDATES_20261211.md。所有更新样例均注释，远程服务器未操作。

补充保存新增核心源码、隔离测试及结果、注释list样例、发布清单和本轮Native DLL（payload/SwvenRoleDispatchTrace.dll）。发布EXE体积约225MB，保留在发布目录，Git记录其SHA256与构建改动；私有密钥及测试PAK副本未纳入。

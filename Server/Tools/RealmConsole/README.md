# 开区管理控制台源码快照（2026-12-05）

原工作目录D:/1.05/开区管理控制台。完整Core/UI/集成编辑器/模板/空服schema/测试源码归档，含最新三爷七点成功率、玛法至尊售价与天数、READY状态保持及此前功能。
使用CqyhConsole.sln及.NET8 Windows桌面SDK构建，现有build.ps1用于发布。没有复制本机console.json、账号服配置、已发布EXE、NuGet输出或日志；缺省ConsoleSettings负责创建本地配置，部署后使用自己的分区设置。
BundledAccountServer是已发布账号服依赖而非本次源码变更，需按现有发布流程从Server/Tools/WsAccountServer构建并放入src/CqyhConsole/BundledAccountServer后打完整包。本次现成自包含EXE在最终统一发布目录，SHA见RELEASE_ARTIFACT.json。

## 2026-12-07 到级自动学习开关

命令/GM页新增到级自动获得未学技能开关，默认关闭，每区bin/auto-learn-skills.flag。已学技能升级、新学技能按当前等级补齐及出生入门技能不受影响。保存后下一次上线/升级执行；需配套本次GS。详../ClassSkillAudit/STARTER_AUTO_LEARN_20261207.md。

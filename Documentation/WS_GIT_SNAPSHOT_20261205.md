# 最终修复Git归档（2026-12-05）

分支codex/ws-sync-105，前一提交ced9fdad。提交所有现有代码、测试和文档修改，并追加原被忽略的Client/Patches/WS-20261205最终15个补丁及列表样本、Server/Patches/WS-20261205最终运行程序/配置快照。
仓库外控制台源码收录Server/Tools/RealmConsole，排除个人console.json和账号/数据库/运行输出。200MB自包含控制台EXE和重复ZIP保留D:/1.05/releases/Final-Git-ced9fdad-20261205，Git记录其SHA和来源；不重复收录.NET运行时构建产物。
Server/NewServer/bin历史配置的既有差异未整表覆盖；精确部署版本以Server/Patches快照及manifest为准，生成器相应修复已经提交。近期GM参数校验、月灵弹道、道士左键、龙枪一次Buff、三爷入口与概率控制均包含。
本次只Git归档，不部署、不重启服务，不新增游戏验收；用户负责玩法验证，远程未动。详细发布步骤见WS_FINAL_RELEASE_20261205.md。

# 三爷武器升级对话入口（2026-12-05）

分支codex/ws-sync-105。用户反馈点击升级武器提示NPC Dialog Configuration Error。旧源码OpenEquipLevelUp的行为不能代表实际WS Shipping；此前将其视作无参数材料升级入口的判断错误，本次以实际发布程序和参考服三爷交互文本纠正。

实际Shipping注册OpenEquipLevelUp→构造BD9510→vtable1D77F98→Parse BD5210 / Execute BD7880。Parse从第三个PC字段读取装备子类型，Execute检查该字符串非空，否则进入BD7930，确实构造该英文错误。它是需要PC参数的通用装备升级界面，不应直接用于三爷。参考NPC6791-三爷.txt的确认升级使用UpgradeCurEquippedWepn；实际客户端也注册该动作（vtable1D77FE8、Execute BD7FE0，打开专用武器升级界面）。

只改role.cpp中6791菜单第一项UI:OpenEquipLevelUp→UI:UpgradeCurEquippedWepn。免费/10万/300万取回入口、材料与金币校验、托管及试刀成败逻辑保持。没有修改客户端包/DLL或配置。

REA当前连接缺失，doctor只读诊断为registration drift；未安装/修复工具，使用既有MSVC dumpbin读取实际Shipping和参考文本，非REA会话。相关disasm保留本目录。

生产Release参数仅重编role；以最新gameworld-privilege-duration.lib移除原role并加入新role，隔离归档/链接。首轮私有归档成员路径和链接库路径不匹配失败，未部署；修正后build-final.log成功，无重复定义警告，候选字符串检查与唯一role成员检查通过。

本地已正常保存停服、备份替换GS并READY：c0813133b319e6d073474c7e56aecf7409d72ca130b302ff41fbdd436b1a6c86。其他配置（含最新月灵spell）、Gate/Manage哈希守界通过。统一候选GS及manifest同步更新。远程未操作，客户端未动；不做游戏探针，面板及实际升级由用户验收，gui_verified=false。

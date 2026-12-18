# 错误GM金额命令保护（2026-12-05）

本地日志06:29:30记录AddMoney(3000000)仅有moneytype=3000000/count=nil，在调用原生AddMoney时触发Lua错误，此后GS进程消失，其余Gate/DB/Manage仍在，导致重登卡进度。没有证据表明角色数据库损坏，没有修改角色/钱包数据。

gs_gm/main.lua对AddMoney、SubMoney、SetMoney和指定角色加减钱函数补类型、整数、币种范围、数量上限检查；缺参数时中文提示，不进入原生绑定。SetMoney允许0，增减必须正数。gs_gm/gm_command.lua首次及缓存命令统一pcall，语法/执行失败正常反馈；OnRunScript同样保护。不更改权限或把单参数金额默认成某币种。

正确金币示例：.addmoney 1 3000000；元宝示例：.addmoney 3 10000。沿用本服money_def原生编号。

使用实际发布cqyh_lua.lib编译私有Lua runner，提取生产金额函数和完整生产GM调度：原故障命令、重复缓存、缺参、非法类型/币种/负数/小数/溢出不调用钱包，合法金币/元宝/清零及错误后恢复执行通过。该隔离执行不代表真实游戏账号测试。

正常停止其余本地服务、备份部署两Lua并启动READY；GS/Gate/Manage和其他配置保持。仓库两脚本按各自基线镜像变更，统一发布候选已更新；远程未操作，GUI=false、用户验收。

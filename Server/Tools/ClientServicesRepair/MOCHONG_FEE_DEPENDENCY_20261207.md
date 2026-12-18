# 魔虫窟扣款后条件不足

上次费用调整在SubItem里增加SubMoney返回值与errSuccess比较，漏加载error_def.pkg。真实绑定返回整数0，但脚本独立Lua状态没有errSuccess时为nil，扣款后即返回brvFail，行为树不再执行原有传送。旧隔离夹具主动设置errSuccess=0掩盖了缺失依赖，本轮已纠正。

最终仅main.lua新增LoadPackage("error_def.pkg");一行。50万金币与其余原有条件/每日次数/传送坐标/兑换/行为树均不改，不增加限制或改变次数，不批量退款或修改玩家钱包。

生产SubMoney返回值和包注册核对完成；8项聚焦Lua测试通过，含旧nil状态扣费后失败复现、显式加载恢复成功、金币不足不扣、每日次数拒绝不扣。传送只是行为分支夹具，不代替真实地图验收。

已备份同步仓库与本地runtime的script/newai/6167_MoChongKu/main.lua，未重启/热重载；已加载的AI需下次加载脚本生效。远程服务器未动。证据D:/1.05/compat-audit-20261207/mochong-fee，最终SHA ad023b50a791c4246bf46b66b897c67dd186146a7bd2543bed65d99fb09cc1e6.

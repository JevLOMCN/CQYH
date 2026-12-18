最新：[2026-12-05同期限与控制台天数](../ClientServicesRepair/PRIVILEGE_DURATION_20261205.md)。新增supreme_days默认7，称号同步特权到期时间。

# 控制台玛法至尊元宝价格（2026-12-03）

当前codex/ws-sync-105。原CWsPrivilege::Buy硬编码188；新控制台GM页自由输入0..2147483647整数，0免费，按当前分区保存commonconfig/setting/ws_privilege_price.txt，格式supreme_yuanbao=188，UTF8。控制台已有文件原子替换并自动备份，新文件同目录临时写后移动；重新读取按钮也刷新价格。分区根路径、GM、赠送、经验爆率功能保留。

GS每笔购买读取一次小文件，余额判断与SubMoney(MONEYTYPE_04)用同一个快照。0价格不调用拒绝零值的SubMoney，正常激活；缺文件兼容188，非法、重复、负数、小数、溢出、不可读拒绝购买，不按0收费。保持原type7和7天续期、称号、挂机解锁、签到，不改存档或协议ABI；不受客户端上传价格控制。

21个实际生产Buy+读配置方法夹具通过，使用真实State保存比较：价格、缺币不扣不激活、钱包扣款失败不激活、0免费、文件修改即时读取、非法配置拒绝、旧默认续期不变。C#11项通过，包含输入边界、独立分区、备份和错误不写。没有启动服务、真实WS/GUI购买或触碰真实角色数据。

正确v2 Release参数只私有编译ws_privilege_runtime.cpp，精确移除auto-battle旧同名成员后从最新wargear库归档隔离链接。控制台发布win-x64自包含单EXE，源字段PrivilegePrice已确认在新EXE中，SHA区别于旧版本。没有重编或部署Gate，没有覆盖本地正在关闭的runtime GS，远程由用户手动部署。

交付releases/Console-Privilege-Price-20261203的控制台EXE、GS与默认价格文件3项，不含商店或物品表。客户端价格静态文案未修改，后台配置真实收费与界面文字同步是两个边界，不能宣称客户端已显示动态价格。证据compat-audit-20261203/privilege-price，覆盖说明在包内。之后改价保存即可按下一笔生效，首次必须新控制台+新GS成套。

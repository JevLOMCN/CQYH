# 打开元宝寄售行掉线修正

用户在本地服点击元宝交易行后掉线。实际客户端日志23:52:45显示`614→1024`，同一时刻Gate日志明确`invalid message id 1024 from client`，随后连接关闭。

## 原因与修正

`external_message_header.h`实际`max_message_count=1024`，`asio_net.cpp`在消息分发前拒绝`messageId>=max_message_count`，合法编号范围0..1023。此前只在上层`ClientPacketSize`和Commerce解码器注册1024，协议fixture没有覆盖到底层范围，不能证明该载体可到达业务代码。

现统一使用未占用的私有编号908：

- 当前客户端614/615/617/618/619/620/621仍是原编号和原字段。
- 登录器包装成908，Gate底层按已注册的变长尺寸解析，然后转换到原有850、1614..1621业务。
- Gate不再注册1024。没有扩大底层消息数组、放开未知编号或绕过身份、金币、物品、价格及订单校验。
- GS/Manage二进制、配置、数据库和玩家物品没有因本次修正而修改。

## 检查与部署

真实生产Gate两源重新编译并隔离链接；实际主路由协议套件1379检查通过，新增使用真实`max_message_count`的范围检查及七类请求从底层尺寸到业务的断言。助手2451检查通过，含解析生产头和Asio拒绝条件。helper和单EXE真实构建成功。游戏GUI验收由用户完成，不把这些检查称作已真实上架或购买。

Gate SHA256：`7030B7B3E6376CE4F1A260539AA47064D0283734C4E9C5A3687B8A798D949A57`。

登录器 SHA256：`FAB5BF3B58473A1394C841D4E735FDB22CE78C29D4FC1F1360961ADBD59D2697`。

发布候选：`D:\1.05\releases\Swven-SingleLauncher-20261211-v30-consignment-carrier`。本地配套备份、正常保存停启与最终就绪记录位于`D:\1.05\compat-audit-20261211\consignment-disconnect\deployment.json`，该文件生成后才表示实际部署完成。远程服务器不操作。

旧v29含越界载体，不应再单独外发。其余七项功能、小退及修理修正保留。

## 不混淆日志编号

Gate的`WS outbound message 658 needs codec`打印的是原生编号658（沙巴克通知），不是新版P商城目录658。当前会话只有余额请求、没有商城目录请求，不能将这条日志当作P商城目录格式错误而修改目录布局或价格。该观察仅用于排除本轮误判。

实际部署完成：2026-12-11 23:57:29，完整status ready=true；GS11176、Gate7576、Manage17440、DB13792。备份`D:\1.05\compat-audit-20261211\consignment-disconnect\backup-20261211-235640`，两安装文件SHA复核一致；无角色数据或远程操作。

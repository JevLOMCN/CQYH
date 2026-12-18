# 2026-12-11 v22 自动战斗真实成功回执结果码

用户已确认v21 F12开启不再断线，不重复验收。当前剩余Ctrl+Q开启/关闭异常。用户日志swven-20261211-214238-a92a0a02：267 enabled=True正常送达、370由真实后台返回；271反复pause/resume也正常送达。271还用于自动恢复，不能将所有271都断言为Ctrl+Q按键记录。日志没有证明输入硬件失效。

本轮明确修正：旧370为本服DoWsBattleSync成功状态0/1，只有成功配置/暂停/恢复才发出。新373名称g2c_game_assist_active，真实处理器RVA CCB4B0在CCB4EF比较DWORD@2==0，再将结果传11C0950写接受状态；非0另显示native错误110。此前直接370->373保留0/1，把开启成功1变成了新客户端失败结果1。现在对经过旧370长度6、状态<=1验证的真实后台成功消息，发送373/6、结果0。关闭同样是成功结果0；不是把关闭解释为失败。不从C2S请求制造成功；服务端拒绝仍走真实错误通知。未修改Ctrl+Q绑定、未强制改进程中的自动战斗状态。

候选167项转换检查通过：启/停两状态、畸形长度/状态拒绝与既有353/保护/设置/技能等边界。保留小退旧包隔离和v21基础用药处理。登录器908D032284B9EF064E157F3C4AD3453710F71BCC75339E6234C783ABEA07C7A9，21:48无游戏/登录器残留后已本地备份替换；备份client-archives/swven-battle-ack-20261211-214755。本轮不重启服务器、未操作远程、未改玩家数据。Ctrl+Q实际GUI效果待用户验收，不把转换测试当游戏验收。

证据compat-audit-20261211/battle-toggle-ack：native373-result-handler.asm.txt、native-acceptance-setter.asm.txt、test.log、publish.log、deployment.json。普通本地Capstone保留text副本读取，不冒称REA工具证据。
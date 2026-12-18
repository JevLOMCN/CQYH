# 元宝寄售物品：剩余时间和价格显示修正（v35）

2026-12-12 01:28:58已备份替换本地登录器。用户截图已证明v34能显示真实物品和卖家，但剩余时间为负、单价与总价为零，本次只修正显示模型。游戏内验收由用户完成，不能将编译和字段检查写成GUI通过。

## 根因与最终链路

原signed OWNCONS1携带675交易历史，原生B40D20把price/finish写入历史对象+1DC/+1E0；寄售物品页B41130实际读取挂牌对象+1D0/+1CC。因此挂牌字段保持0，UI显示0.00并用0减当前时间。

现kind2真实在售订单转674的24字节挂牌行，用OWNCONS2签名绑定真实role/epoch；Native调用原生B40920(manager, manager+E8, count, rows)，由原生方法清列表、解析Item19与挂牌字段，再发送F1更新当前真实寄售面板。去掉临时切page3和历史103事件。kind4交易历史仍走675，公共列表和物品详情保持原路径。保留完整模块/代码/dispatch/角色/线程/当前页与物品边界检查。

真实字段映射为：原MS行start+16→挂牌行+12、finish+24→+16、unitPrice+28→+20。原生formatter从链表node+1DC读取截止时间，减已由真实Begin同步的Unix serverTime；从node+1E0读取单价整数并乘0.01，乘实际物品数量得到总价。不改订单金额、截止时间或数据库，不需要重新上架已有订单。

## 检查与交付边界

检查依据同SHA客户端实际parser的stores、链表头16字节偏移、formatter的loads及金额常量；使用非零且不同的起止时间、价格及多数量物品，区分挂牌模型与历史模型，并检查空单、重复ID、截断、身份和旧schema拒绝。具体检查输出保留于commerce/consign-v31/listing-v2。Native DLL、helper和单EXE均实际构建成功。未代替用户执行上架、购买或改玩家物品。

仅更新本地`C:\CQYH\swvenClassis\JinlinLauncher.exe`，SHA256 `58CAE073BAEA11F234DC03DE9078750EFF30A61D9CF757E697EF64A354DBB2EE`。发布候选`D:\1.05\releases\Swven-SingleLauncher-20261212-v35-consign-fields\JinlinLauncher.exe`，备份`D:\1.05\compat-audit-20261212\consign-listing-fields\client-backup-20261212-012852`。

服务端未启停；GS1620/Gate5672/Manage17852/DB18796 PID与全部服务端文件保持。客户端PAK保持B0663CAA…，远程服务器未操作。最新29个安装文件SHA已核对。直接启动当前本地登录器、打开已有“寄售物品”列表即可验收时间、单价和总价。

## 2026-12-02 元宝显示、GM与删角色Gate修复已本地真实验收

分支codex/ws-sync-105，保留全部脏改动。本轮用户授权启动本地验证；仅自建账号角色1686/1687，远程服务器未连接或修改。

- 确认并复现上次Gate755B7E...发布回归：错误使用Server/build/vs2022旧Release对象（ws_protocol/external_message_handler为11月27日），导致GM无效和删角色无回包。原v2 Gate C47A0D7C...两链均正常。不是业务配置改坏；旧包撤回，同名下载EXE已更新。
- 正确基线Server/build/release-publish-20261201-v2，原Gate哈希与本地基线一致；只重编ws_money_protocol/ws_commerce_protocol，私有对象与隔离链接，不混旧树。补全144/145→148/149后657真实元宝同步、WS598→c2m_check_real_money包裹查询。
- 最终Gate SHA256 59A3D8597D6000BBB862D3128225DC056CB9DD9CC8C2EA5DDF66FA1BEED1C5BD，9948672字节。505协议检查通过。
- 实际WS：新角色钱包与657均10000；.addmoney 3 123后钱包/657均10123；打开包裹598→657=10123；正常小退DB重载仍10123/金币50000000，未重复赠送；自建角色删除1006、恢复1007均成功，无业务错误。8项断言通过，所有自建连接退出；GUI=false。
- 本地Release runtime保持READY（D:/1.05/releases/ws-release-20261201-v2/runtime），临时测试赠送开关已恢复，源码运行实例未并行启动。已正常关闭本轮最初启动的server-runtime-ws账号服，未强杀游戏服务。
- 交付D:/1.05/releases/Gate-Yuanbao-GM-Delete-Fix-20261202/gateserver64.exe，仅换Gate；精简发布目录已同步。证据compat-audit-20261202/yuanbao-live/ACCEPTANCE.json、final-live.json；baseline2.json/候选失败记录全部保留。

---

# 包裹元宝显示同步修正（2026-12-02）

用户确认测试建角金币到账、包裹元宝显示0，商城未查看。建角开关及调用已生效；没有远程钱包读取证据，不能断言发放失败。参考C#“打开角色背包”处理器发送657（6字节，UINT32余额），普通货币148/149与该元宝显示信号分开。当前Gate通用钱包转换未发657，确认为相关协议缺口。

ws_money_protocol.cpp在完整144→148后，以及第3币种145→149后，按序追加657真实余额。其他币种原路径保留；超过UINT32不截断，不追加不准确余额。无Lua/角色钱包/存档/GM权限修改，不重复赠送。保留原生钱包完整同步和增量包。

验证：生产转换函数专项，包括10000元宝/50000000金币全量，元宝增量0/10000/UINT32最大值/超过32位保留64位；完整Gate真实入口504边界检查通过，验证两帧尺寸与真实余额。按当前Release生产CL/tlog参数仅编私有money对象，链接原Release对象到私有目录，未覆盖运行输出；没有启停或连接真实游戏服。

交付D:/1.05/releases/Gate-Yuanbao-Display-Fix-20261202/gateserver64.exe。证据compat-audit-20261202/yuanbao-sync/build.log、test-all.log、compile.rsp、link.rsp。GUI及远程钱包验收待用户重登；此前金币到账角色无需重建。若显示仍0，须核查实际钱包，不能把本次显示修正冒称发放已验收。

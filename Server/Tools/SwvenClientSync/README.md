# swvenClassis 本服接入（进行中，不能作为完成版发布）

目标客户端 `C:\CQYH\swvenClassis`，当前服务端为本仓库的 C++ 多进程服。
Cursor 使用的 `D:\TLCY\天龙传永` C# 服仅是参考，不是部署目标。
源码分支保持 `codex/ws-sync-105`，开始基线 `8d605f53b`；远程服未操作。

## 已核实的基线

- Shipping SHA256 `084CECE9319D45D5DCD9702C79D7C78DC922C0ADE300C965ED1B32B5D058D26E`。
- MirG SHA256 `4ED0EAFDA9E086A246A496898C07D0AC8F1FB9669CA52A376685FB43D070B5D2`。
- 资源使用 `swven_multi_tables.bin`，1536字节六表；实际PAK的 hint/item/achievement/pklist 四张表探针通过。
- 使用用户提供的 `D:\客户端编辑\Mir3DEditor\publish` Crypto/StormLib 组件只读检查。
- 原始新客户端PAK、Shipping、MirG及参考 launcher.ini 没有替换。
- 本服运行目录 `D:\1.05\releases\ws-release-20261201-v2\runtime`。本次正常启动成功，GS26116/Gate28560，后续以实时status为准。
- Gate实际监听 `10.0.144.46:18701`，原BS为 `10.0.144.46:8701`。不能把 `127.0.0.1:18701` 当成本机已绑定端点。

## 原交接中需要纠正的协议结论

`capture_profile.py` 按TCP序号重组、验证重复/重叠，直接解开1002偏移90处的zlib表，再按该表切帧。
不沿用旧枚举来滑动重同步，不补零伪造登录协议块。

对用户本机 `C:\CQYH\封包.pcapng` 的8701流47，完整83297字节下行严格解析出1329帧，resync=0。
协议表解压为1023个int32（4092字节），SHA256
`ddd64043c0a36aba39b3cc09dd3e7c934d451d657914038f3e60fdb63d16920b`。

| 消息 | 真实证据 | 原文档误判 |
|---|---|---|
| C2S1001 | 本次样本260B，载荷已封装，不能直接套旧164B的票据偏移 | 按164B字段读260B |
| S2C1002 | 变长；样本867B=90B头+777B真实zlib表 | 固定补零到867B |
| S2C1012 | 定长4B | 3B |
| S2C695 | 定长16B | 100B（误把后续帧并入） |
| S2C696 | 定长6B | 漏识别 |
| S2C732 | 定长130B | 漏识别 |
| S2C1004 | 变长；此样本1540B，不是所有账号固定1540B | 849B |
| S2C1005 | 变长；此样本260B | 96B |

旧本服协商表与本次新表有455个槽不同。按实际运行代码中注册的FString名称/槽位恢复650条S2C消息；558条与旧参考枚举同名，其中376条编号不同。
见 `profiles/s2c-names-084cece9.json`。名称匹配只证明编号关系，不证明字段、封装或业务兼容。
例如进场39→40，角色数据64→65，新17是 `g2c_sync_role_key`，不能直接转发旧17物品同步。

## 本地诊断链与当前验收状态

诊断源码位于 `Client/Tools/SwvenLoginTrace`（Client目录受仓库既有ignore影响，不能因git status不显示就遗漏源码）。
它不是正式登录器或服务端发布补丁，不能发给玩家。

1. 向**本服**账号服8011注册独立 `swp*` 测试账号、正常登录、取得真实票据，不使用真实玩家账号。
2. 保留原客户端启动签名和原Hook；只读观察网络。原Hook只改IP，保留8701端口，不支持配置中写一个目标端口就自动改端口。
3. 临时桥仅绑定127.0.0.1:8701，且通过TCP owner PID验证只接受本次自建客户端进程。
4. 当其260B首包到达后，向**同一**已认证账号会话申请新票据，交本服Gate现有 `/ws/consume` 验证。
   冷加载可超过30秒，不能在拉起游戏前拿票后一直等，也不能采用“最近一张门票”、固定账号、全局relay_login文件。
5. 角色数据仍取当前C++服。没有回放第三方角色列表，没有伪造角色或进场成功。

| 阶段 | 目前结果 |
|---|---|
| 资源解密/版本指纹 | 通过，只读 |
| 正常本服账号认证/票据/Gate验证 | 已实际走通 |
| 新客户端首包到达正确本服入口 | 已实际走通 |
| 1002真实协商表与4B状态包 | 已发出；修正后不再立即断线 |
| 正常选角/创角面板 | **未通过，用户确认仍停在开门** |
| 正常创建/选择真实角色 | **未完成** |
| 场景同步与进入场景 | **未完成** |

失败记录保留：run1原Hook保留端口，连接未到Gate；run2旧表/3B状态/849B列表后客户端主动断开；run3正确协商、暂扣未编码列表时连接保留；run4仅自建空账号的849B兼容列表实验仍停开门。
不能把run3暂扣列表后的连接存活、服务READY、进程存活计为“登录选角成功”。

后续突破：从本次自建客户端的标准 `libcrypto` 公钥接口取得网络1024位公钥，离线参考流109/109个块均通过PKCS#1 type1校验。
S2C关键变长包为4字节头加128字节RSA块，块载荷上限117字节，密文区再XOR129；不能使用会先哈希的 `RSA.SignData` 代替。
1004解包1359B、1005解包158B，内部角色记录仍有固定字节重排；早期两次创角证据之后，正常七角色快照已确认名字前七字节等有限映射，完整未知字段仍不能猜测。

`launch-rsa-v1` 为下一轮自建空账号实验：仍经真实C++账号票据认证，使用临时桥进程内生成的RSA私钥封装真实空列表，子进程仅接收公钥。
仅在 `RSA_public_decrypt` 的原公钥模数/指数精确匹配网络键且输入128字节时选用本服公钥，随后调用原验证函数，不伪造验证结果；其他公钥和启动签名路径保留。
纯数学分块边界检查已通过，但不能据此称原生客户端选角/进场通过。

后续实际结果：run-rsa1..4均未进入选角；run-rsa2只读客户端协商表已与原新表SHA完全一致，原生加密Launch.log也确认收到了1002/1012/1004。
标准libcrypto公钥上下文重导入成功，导出入口在初始化后未被改回，但导出及默认内部public_decrypt方法均未记录到角色列表解密调用。
因此不能将本服公钥已导入等同于真实消费路径已适配，也不能把无解密日志简单归因为未收包。

独立Python验证`codec-independent-fixture`：与桥同源SignFrame生成的1540B空列表，12块均通过严格PKCS1；明文117×11+72=1359全0，头/XOR/填充与成功参考一致，排除当前实现的填充off-by-one。
当前单变量诊断`--fixture-bit15`仅开启新参考比旧profile多出的bit15，保留每周特惠/战功关闭；位的业务语义与实际选角效果尚待核实，禁止直接作为生产默认发布。

该单变量实验随后由用户确认仍停开门，不能并入正式profile。静态已发现bit15过滤TreeListData的type67菜单行，不能命名为RSA开关。
下一版`RoleDispatchTrace.cpp`只在版本getter、原回调地址和可写数据页都匹配时，对1004分发表槽做原样转发观察；不改受保护解析器代码、参数或返回值，失败则跳过。

ACK头偏移已交叉确认：75是新增DWORD，79是日期字符串（UTF8转换），90才是zlib起点；callee133ee40的源参数为packet+90、size-90，输出4092。
只读客户端实际解压结果已与参考4092B表完全相同，因此不能误将packet+79日期转换调用当成协议表解压。

资源六表、TCP XOR和新增角色/场景封装必须分别核实。
可选RSA调用元数据hook遇AccessDenied5，已停止尝试该hook且默认关闭，没有绕过页保护；当前只读恢复网络接口的回调代码地址。
新客户端的进场处理入口确实委托到MirG虚接口slot6；其他关键解析入口包含虚拟化代码，不能按旧Shipping地址安装旧DLL。

## 工具

2026-12-10正常另服成功基线已采集，详见工作进度最新段。私有输入位于`swven-success-capture/session-01`与`session-02-scene`，严格协议报告位于`swven-login/wire-codec/success-session01`与`success-session02`；这不是本服接入验收。
角色与外观映射分别见`mirg-decoder/role150-success-map.json`、`avatar150-success-map.json`，未确定列不得随意补映射。正常场景链见`mirg-decoder/NORMAL_SCENE_INITIALIZATION.md`：需要真实角色/地图注册、Loading/SeamlessTravel完成、正常LoadFinish及服务器40，不能仅切state4。

`PassiveCapture`为限时本机只读采集器，支持等待用户启动或显式绑定用户已确认PID；验证路径/SHA，不注入，不执行客户端函数。只采游戏TCP端口与已验证的角色/外观元数据，登录日志去除命令行/票据/口令行。原始PCAP和角色名称仍是本机私有证据，不得进Git或玩家补丁。结束时写`stop.request`并对记录的自有capture会话Ctrl+C，禁止按进程名盲目结束服务或玩家客户端。

后续真实libcrypto入口的独立静态证据为`login-sequence-audit/LIBCRYPTO_REAL_ENTRY_AUDIT.md`；当前库直接E9导出桩不会被vendor Detours自动跟随。候选改为验证同模块真实入口签名后透明调用原RSA函数，不能把静态地址发现或Attach0当作实际消费者已覆盖。

```powershell
# 只读资源验证，输出目录必须尚不存在
dotnet build Server/Tools/SwvenClientSync/Inspector/Inspector.csproj -c Release
Inspector.exe C:\CQYH\swvenClassis D:\客户端加解密\keys\swven_multi_tables.bin D:\1.05\新的审计目录

# TSV仅包含一个TCP stream，列为源端口、TCP sequence、tcp.payload
python Server/Tools/SwvenClientSync/capture_profile.py stream.tsv 新输出目录
```

Inspector自动带StormLib.dll；缺失native DLL会使PAK探针失败，不能因此认定密钥错误。
脚本输出的summary/size/name表不含票据、密码或角色载荷。原始抓包、内存代码片段和INI备份仅留本机审计目录，不纳入玩家补丁或Git发布快照。

本轮审计根：`D:\1.05\compat-audit-20261210\swven-login`。
临时启动备份IP.ini，正常结束时仅在文件仍等于本次候选时恢复；不覆盖期间他人的编辑。
用户已确认没有配套服务端/协议源码，后续继续从新客户端恢复角色列表及创建回执的真实封装，再接本服进场同步。

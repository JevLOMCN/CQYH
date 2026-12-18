# 珍宝商城筛选（2026-12-05）

## 断点

实际Shipping148c90静态取证：ASClickDropMenuAvaibleType原生注册表指向11F9D50，经E168A0/DCA450/DCC8C0到DCC310。筛选类型0为全部，1依据客户端物品RequireClass判断可用，2检查67字节商城记录的byte10与角色职业位。当前Gate将byte10留0，因此本职业栏始终为空。原生UI初始化FF0EAF/FF0F37向前两个选项传入GoodsType3/GoodsType2；用户报告两项显示与内容相反，本轮只交换这两个标签引用，不改变原生筛选算法/购买逻辑。

REA配置的Ghidra引擎目录不可用；未改工具注册/安装/安全设置，回退本机dumpbin做离线静态分析。以上不是REA Evidence或GUI实测，原始native-filter.txt/native-labels.txt与Shipping SHA保留。

## 修正

客户端：在已有整Shipping哈希守界通过后，精确验证两个LEA指令，再交换其本进程内标签目标；第二个写入失败回滚第一个。其他补丁占用则跳过；不修改磁盘Shipping。MallFilterLabels选项默认开启，现有INI全部保留。本职业第三项标签不动。

Gate：商城658目录的byte10填真实职业位。读取当前运行setting/item.txt、item_armor.txt的UTF-8/ASCII列RequireClass，启动后的首次目录请求缓存一次，避免逐包读文件；不新增独立索引、不改商品数据/价格。七职业按WS0..6，通用商品mask127；铭文石21001..21007及绑定21011..21017按RuneItem实际职业限制归类（原生一般携带字段允许全职业，不可直接当可洗职业）。未知模板不冒充全职业。配置改动后应随Gate正常重启加载新缓存；当前目录28条均已核对来源。

## 检查和本地更新

生产Gate模块测试验证658每行67字节、职业位/标签/原价/现价保持、七职业单项和通用位、铭文石职业、UTF8 BOM/CRLF表头；客户端生产标签函数提取测试覆盖精确两目标、写入失败回滚、签名不符和手动禁用。两测试退出0。仅编译ws_commerce_protocol.cpp和完整客户端DLL、隔离链接最新Gate，保留修复油242/344和随身修理93/94/134对象；GS/Manage/全部配置不变。

用户已确认退出客户端，替换前再次检查无进程残留。仅本地ws_105_visual_patch.dll备份替换，Shipping/INI/物品/技能表SHA保护通过；不更新远程客户端源。Gate正常保存停服后备份部署和启动，最终状态见deployment.json。远程服务器未操作，玩家物品未修改，GUI由用户验证。

证据与候选：D:/1.05/compat-audit-20261205/mall-filters，checks.json记录最终DLL/Gate SHA，client-deployment.json记录本地覆盖与保留项。后续Gate链接基线为本目录gate-link.rsp；GS继续使用durability-oil完整库，不回退。

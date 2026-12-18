# WS协议审计

使用PowerShell 7，在工作区执行：

```powershell
pwsh -NoProfile -File D:\1.05\1.05CQYH\CQYH\Server\Tools\WsProtocolAudit\Audit-Protocols.ps1
```

可用-Reference/-Server/-Logs/-Output替换路径。只读参考C#源码、当前codec和最新Gate日志；写入指定审计目录，不接触运行服务。

输出完整720类JSON、中文完整协议CSV、全部待适配缺口CSV、最新Gate实测缺口JSON/CSV、源码case映射索引、重复ID和特性/override冲突报告。字段注明声明长度与标量真实写入宽度的区别，数组/字符串需要继续看序列化器及producer。

当前显式语义映射目录在脚本inMap/outTargets中，新增转换后应同时更新该目录；自动case扫描用于交叉筛选，不能把case存在、同号、同长度或拆包表长度当作功能已验证。181/183虽然有case但return No，明确排除有效支持。日志outbound为native编号，inbound为WS编号，分开记录。

本次提取字段总数1325，与既有独立reference-packet-attributes.json的字段总数和每类字段数一致；720类方向数309/411一致。特性/override冲突5项，重复特性包号组10项。引用只含协议结构、源码行号/哈希；不复制硬编码默认密钥、账号票据、日志IP或会话payload。

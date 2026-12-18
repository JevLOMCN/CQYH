# 拜师和社交聊天协议修复（2026-12-05）

用户反馈申请拜师无效、私聊/队伍/行会频道均收不到。沿用codex/ws-sync-105及上一轮社交/队长/查看面板修正，不操作远程，GUI和聊天实际验收由用户负责；本轮未运行自建账号、联机探针或客户端测试。

## 聊天

原DecodeChatInbound只接131的附近/地图/世界，未接真实529；EncodeChatOutbound同样拒绝角色/队伍/行会目标，并把合法GM位当非法location。现529变长头4、target@4、message@8按参考转原生C2M_CHAT_MESSAGE，支持ID私聊和message\0+targetName\0的名字私聊，检查整体长度/UTF8/终止符/原生256字节容量。仍交Manage做在线、禁言、频率、地图、关系资格处理，不直接向任意Session发伪造聊天。

入站队伍/行会纯频道基值由Manage用发起人的真实成员关系解析；完整ID仍须匹配自己所属队伍/行会，错误关系返回正常业务错误，不走默认踢线。出站允许真实角色/队伍/行会消息，按541写source/target/location/level及原始正文、名字，保留GM标记合法性，不把位标记当location。GS附近179及原群聊541语义保持。

原生M2C_CHAT_MESSAGE不带等级，Gate此前依赖自己连接上的等级缓存，会丢掉跨Gate消息。Manage现在从真实CRoleData取源ID的byLevel，通过16字节头中bitfield未用的13..15字节打标；不改变native结构大小、字符串offset16或固定CRC，原生客户端忽略这三字节。Gate只信任明确WS标签；旧无标签消息仍用实际角色缓存，绝不使用接收者等级填别人的发言。纯系统消息继续等级0。

## 拜师

新增ws_master_protocol.h，补534申请、535同意、536拒绝、538收徒及539/540响应、542离开、543逐出、544师门查询、546出师与旧名册请求适配。所有长度和目标ID受校验，角色等级、师徒容量、已有关系、分区与保存仍由原生MasterMgr执行。出站544..573的已核实固定协议按C#字段声明和native结构大小static_assert转换；548真实teacher/学生记录、546/547名册按count和记录大小核对，包含550/551申请回执/对方提示、552接受、553/554拒绝，以及568/569/570关系更新。没有用空白成功包绕过资格或数据库。

不把参考C#未声明的取消编号补成猜测业务，未扩写545祝贺富文本等与本请求无关的扩展。字段表留reference-master-packets.json。私有Release编译3个生产对象（ws_protocol/ws_chat_protocol/message_handler_client）并隔离链接Gate/Manage；未改GS、配置、客户端。部署结果/备份/保持文件SHA以compat-audit-20261205/chat-master/deployment.json为准，候选未验收前不宣称功能已通过。

本地部署已完成，READY；Gate23108/GS13104。

gateserver64 SHA256 `d5a6293903f096f66f3975f677a021fa41af60bb3a571cbd5b2b1c2a3abe31ec`。

manageserver64 SHA256 `0e1406a77bfa8d3f4a47621a0a8924547f6f066cf806252558414382af229835`。

# 当前客户端全部聊天类别与真实后端边界

当前UE EChat_Channel：World0、Nearby1、Guild2、Team3、Private4、System5、Hint6、Trumpet7、Trumpet_World8、Army9、Sworn10；11是Num、12是MAX。此枚举是UI类别，**不是直接写入服务端的目标ID或location值**。

|界面/用途|真实请求与目标|服务端业务|本次适配|
|---|---|---|---|
|附近/屏幕|132，90000001，normal location1|GS cctScreen，地图/频率/禁言|location低4位，剥除不具权限的客户端GM hint；131|
|同地图频道（若入口显示）|132，90000002，normal1|GS cctScene，地图限制|131，保留目标，不当世界频道|
|世界/大区|132，90000003，normal1|GS cctGroup，等级、金币和频率检查|131，保留实际扣费规则|
|普通传音/喇叭|132，90000003，trumpet6|GS原生消耗喇叭物品|131，保留location6，不能转normal绕扣料|
|普通私聊（ID）|529，角色类型0的真实ID|MS OnClientChatMessage，目标在线/地图/禁言/黑名单|删除新location@8，正文移到旧@8；529|
|普通私聊（名字）|529，target0，message\0name\0|MS按真实名字查角色|同上，保留两串，UTF8与长度检查；日志不记名字|
|队伍|529，type7真实队伍ID|MS真实队伍成员广播|同上，不凭UI类别3伪造队伍ID|
|行会|529，type6真实行会ID|MS真实行会成员广播、权限与禁言|同上，不凭UI类别2伪造行会ID|
|好友聊天专窗|526，真实角色ID，color@8，正文@9|MS互相关注、在线和地图检查|补变长边界及526原字段路由；537真实等级和新头已配套|
|系统提示/顶部Hint|只由服务端发出|既有GS/MS179/541→当前181/541，正文@20两串|原路由保留，不把玩家输入授权成系统消息|
|跨分组全区/全服喇叭|目标90000004，UI归World/Trumpet_World类别|native名称为cctServer，注释明确含多个groups；当前GS OnChatMessage没有cctServer分支|明确未开放，不映射成90000003，避免错误收费/广播范围|
|军团Army、结义Sworn|UI有类别9/10|当前backend没有与此类别对应的完整频道业务|明确未开放，不映射成队伍/行会；保留target/location和route=unavailable诊断|

以上“已适配”表示真实请求、字段与原生业务连接已实现，**没有声称已由多个在线玩家逐频道GUI验收**。合法但未开放的频道返回路由原因，外层应继续显示清晰不可用反馈，不能在false后落旧case132透传。root可按实际界面入口决定是否禁用未开放入口。

## 普通GM输入与服务端权限

附近输入 `.help help` 可走已注册只读帮助：运行脚本 include/command_table.lua 的 `help` 绑定GS gm_help，说明为中文“帮助指令”；当前TEST_ENVIRONMENT=1。不要拿猜测 `.addMoney` 作为协议是否成功的验收。

当前bGmComandEnable=false只表示MS OnClientGMCommand跳过角色名限定；命令仍走实际Debug/Final命令表。若程序定义_FINAL，还有用户/IP白名单、GM等级及命令等级检查。客户端的GM展示hint没有授予任何服务端权限。

既有MS普通社交529的dot命令分支直接调用Debug/Final处理器；本轮未更改该已有权限分支。它与公共131由Gate转专用GM处理器的入口不同，是否统一应由主任务据本服配置决定，不能因名字叫“普通聊天”假称它没有GM入口。

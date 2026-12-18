# 幻翼顶部入口、完整状态与首次激活回执（v37）

> 用户已确认v37幻翼菜单出现并可打开面板；闪烁和黑白模型仍异常，v38只更新GS隔离本人显隐回显及无关420刷新。面板稳定/颜色由用户继续验收，详见WS_SWVEN_WING_VISIBILITY_ECHO_20261212.md。


2026-12-12 02:03:02本地正常保存、三文件备份部署并重启READY。GS/Gate/登录器成套更新，当前进程{'manageserver': 20096, 'dbserver': 26352, 'gateserver': 6016, 'gameserver': 13644}。远程服务器未动；玩家物品和数据库未直接修改。游戏内菜单、激活、外观均由用户验收，不把编译/只读诊断写成GUI通过。

## 真实断点

当前客户端幻翼菜单配置RequireLevel=30、HideInUI=false，自己服务器真实Begin角色40级。正常UAC只读当前自建本地游戏，模块SHA严格固定；实际WingManager当前化形39506，但开启标志0、等级0、拥有数0。服务端已记录拥有并提示“已激活”，客户端却仍“未激活”。

392实际分发D04550，转受保护MirG interface slot3，完整状态未落入Shipping管理器；393实际D049D0，原8字节明文(roleID,wingID)正确、已更新currentWing。不能把decoder多出来的4字节本地头误作wire新增字段。真正激活通知是395/D04AF0，394未注册。颜色异常截图已记录，但本轮未篡改393编号、字段、职业或AvatarData/材质。

菜单另有独立门禁：FEBBF0检查真实30级与HideInUI，并经12E28B0将menu59映射到system12；12F370模式3会隐藏一组功能，实际当前模式0，已排除。WingManager.open164是面板可打开条件，不能只设它就称菜单已修。系统第二map的只读结果是Map range，未冒称已成功读取可见值。

## 最终实现

1. 后端真实907/392完整状态经已有RSA签名12通道，OWNWING1绑定真实selectedRole/epoch；不再把它投给未落地的MirG392。签名、模块/机器码、角色、线程、原生加载/游戏状态、数组和模板边界全部保留。
2. Native用验证过的6D900原生int32数组赋值方法写入实际slots/owned，原生分配器管理容量；依据实际getter双分支RIP推导Manager地址，同步真实current/level/open，不编造拥有或客户端假升级。
3. 真实WingEnabled只投影到原生12E4240的system12，不覆盖其余31项或区服模式。真实MenuBar.InitMenuSlot排原生19F刷新，原生等级/隐藏过滤保持。状态变化通过原生分配事件1AA刷新翼数据，重复body且Native实际状态/菜单状态一致时幂等。
4. 服务端正常Refresh/加载和首次授予中，有支持的真实owned mask但level0时初始化为1，真实ApplyWingLevelAttr(0,1)只执行一次。依据原生395首次激活至少level1，不直接SQL修改角色，不重复升级已有等级。
5. 仅真正新Grant且Equip成功时发395，4字节真实wingID；Gate907校验和helper原生RSA395同步支持，已有拥有/普通查询/重登不伪造激活通知。保留v36显隐同值无副作用修正。

## 检查、交付和边界

Native95项真实schema/Parse/role-epoch/截断检查及完整Handle编译；Managed64项snapshot/真实395签名/393保持；7项生产初始化提取检查；Gate44项实际生产协议检查。GS单对象、Gate单对象隔离链接，Native/helper/单EXE均构建成功。只读证据与机器代码源在wing-menu-static、wing-state-wire，非REA实时反编译结果；未修改MCP注册。

三文件SHA256：

- GS `253E9E09A2549AC02E450001755C80F443584D9564E458DE549464601BA5E425`
- Gate `701681F350A5074A170F8016A12AB3F19E26A94057E39C0D78BE8CB82D266147`
- 登录器 `5F211E49F89CBD3DD31BFF659AA545B3BFB01ADACD6863B9C7A088E0EEE1BCE0`

本地客户端`C:\CQYH\swvenClassis\JinlinLauncher.exe`已替换。备份`D:\1.05\compat-audit-20261212\wing-menu\backup-20261212-020213`；发布候选`D:\1.05\releases\Swven-SingleLauncher-20261212-v37-wing-state\JinlinLauncher.exe`。PAK B0663CAA…及其余26个安装文件保持。当前29个安装SHA已复核。

用户直接重新登录现有角色，检查顶部坐骑→幻翼入口、角色幻翼提示、拥有列表/当前外观；旧已激活幽光无需再发放道具。新道具激活、升级、技能槽、下次维护保存和模型颜色是否正常仍属于用户游戏内验收，未预先宣称全部通过。

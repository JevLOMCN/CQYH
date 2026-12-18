# v61 零持久妖术弹专项诊断与新证据

状态：v60用户实机确认00025两AnimSet补引用仍无施法动作。因此上轮资源缺引用只能算配置差异，不能作为已经定位/修复零持久故障的结论。原修复效果未通过验收。

当前实际客户端22676存在时，普通及require_escalated进程只读OpenProcess均返回Windows错误5，不能采实时pawn。用户随后已退出。没有改变进程权限、物品、持久或玩家存档。

## 最小只读诊断（本轮交付已冻结）

OwnedSorcererDiagnostic.h，最终输入SHA256 8DEC211C3D54966C5A57D9FD9737A76ED0533BA26158FAD85E98F60497492AB9，cl /Zs /W4 /EHsc /std:c++latest /utf-8编译exit0。root会统一加入刷新顺序、游戏线程和异常隔离守界，最终集成哈希由root记录。

入口是现有RoleDispatchTrace::Install取得image/main以后，在进入for(;;)之前调用owned_sorcerer_diagnostic::Install(main,output)。仅替换既有可写opcode95槽，且必须等于真实native original image+0xCCE960并匹配完整16B首码4C8BDC4154415541564881EC80000000。原函数调用和返回值保持，网络包不改。只记录当前signed session自己的role、3201或32100..32199、真实25Bprepare包，每秒最多一行。

记录wire spell/level/rune/serial24、weaponFactor20/attackFactor22；调用前后当前请求ID、serial、ability state、weapon template type、attitude/lastAttitude、性别、PlayingAnim、model、已加载3201模板及其rune/bClientPlayFirst和是否匹配wireRune。字段只读自当前UObject注册表及原生属性metadata，并校验own controller→pawn、角色ID、instance type、Readable。

诊断没有直接hook/调用PlayAnimation，不宣称测得动作返回值。PlayingAnim是当前对象字段快照，未宣称它证明所有动画节点已播放。没有日志时，不能把空白解释为没有施法，需要先检查diagnostic armed行及opcode95真实回包。

## 进一步已证实的静态差异

1. 3201_noRune是四个妖术弹分支里唯一显式bClientPlayFirst=true的模板；Rune1/2/3未配置此项，沿默认false。其他动作数据和New1/2名字相同。
2. ItemBag::_LoseDur在0持久时调用Item::OnUnEquip→CRole::UnEquipRune，移除武器铭文节点，卸下/重新装备技能栏，并向客户端DoEquipRune(...rune0...)。武器本体仍留装备槽，GetWeaponType没有直接dur判断。
3. 运行v60 GS4352日志06:29:50及随后连续动作，妖怪192施放后均触发32010（无铭文子弹）而非魔染印32012，支持0持久后服务端实际无铭文分支。日志不含本地模型、姿态和wireRune，不能替代新诊断。
4. 服务端OnCastSpellEx把妖师左键3200在有目标时提升为3201/3217；若客户端只执行过3200本地动作，服务端后来发来的3201不能假定已经在本地播过。
5. 当前Shipping native opcode95 handler RVA0xCCE960最终调用0xAD12E0。后者0xAD148D测试ability+0x44C bit4（bClientPlayFirst）；当本地角色且self+0x82C serial等于wire serial时，进入existing-local-instance查找，缺实例则到0xAD1903返回，不走0xAD1533新SpellComponent实例创建。
6. 若走正常新实例路线，0xAD162C虚调用GetWeaponType，0xAD165A调用0x118BC10选组件。动画runtimeProc的实际入口0xAC3D90，经actor虚表+0xCF8调用PlayAnimation；上一轮只修改AnimSet无法改变前述提前返回。

下一次复现优先判定：wireRune=0是否对应selectedByWireRune/clientFirst=1，before request是否3200而wire3201，serial是否相同且before/after动作不变。若满足，该日志能直接定位服务端提升主技能与客户端先播标志之间的跳过。候选修正方向是让无铭文3201使用原生server-prepare动作路由（bClientPlayFirst=false），不加硬直/时长/伤害/额外攻击；在获得本轮实际回包前不把它当已证实修复或替换冻结生产输入。

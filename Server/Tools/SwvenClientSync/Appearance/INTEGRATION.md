# 新版幻翼和时装接入

这是实际原生玩法模块及隔离数据候选。尚未部署、尚未由玩家界面验收；不要写成已上线通过。原始依据为当前 swven config、当前 Shipping 的只读处理器与本机参考服务端。906/907 是本服私有载体，不能直接交给当前客户端。

## 功能

- 26种真实幻翼的激活、化形、显隐、收藏生命加成、60级升级和两种材料检查。升级先完整检查普通包和资源包，再消费，不用旧的INT16总数累计。
- 当前原生293/2字节是升级，296/2是查询。294/10字节是`wingID:int32, slot:int32`；槽0/1/2分别要求幻翼20/40/60级、化形之力200/400/800。支持移出`slot=-1`、拥有校验、同翼不占重复槽、三槽正常保存。
- 等级的主属性、准确、魔法命中、圣伤、圣防、灼烧/流血强化与抗性、恢复和战力；槽中被动技能按当前描述生效。参考服状态触发几率为`strength/(strength+cap)`：减速cap3000、定身4000、流血/灼烧2000；实际命中且伤害大于0才触发。2576为2秒减速50%，2577为2秒定身，2578/79按参考Buff每秒30、3秒且保留1HP。
- 三个主动27128涅槃离火、27133烈阳灼心、27136帝巡皇狩由技能槽授予并撤销。原生技能冷却/准备/硬直继续执行；CD120000ms、准备500ms、硬直250ms来自当前spell。护盾剩余量和羽毛数写原生Aura的nX，随正常Aura保存；不靠仅内存计时绕过重登。
- 当前15种三部位Couture，96种实际永久/7/14/30日激活物品、期限延长、重复永久拒绝且不消耗、选中/脱下/显隐、到期撤销、35个职业套装行的实际属性和战力、自己及周围玩家展示。当前CoutureSet所有TempAura均为0，不伪造触发效果。
- 当前item还含6个Couture5/6限时外形物品，但当前Couture表没有其外形条目13..18，不能宣称这些不存在的外形可激活；它们不在96个受支持物品映射中。当前幻翼表同样只有39501..39526，不生成物品表占位名字的不存在幻翼。

## 持久变量和原生属性

- 1957..1959：幻翼槽0..2，原生wingID或0。主任务已核空并预留。
- 1960..1974：15种时装到期Unix秒，0未拥有、-1永久、正数真实到期时间。
- 1975：三部位选中Couture ID各5位、显隐位15..17、翼隐藏位18。
- 2046/2047：保留既有原生幻翼等级/拥有mask，不改ABI或数据库块。

保留原生`EquipWing/UnequipWing/ApplyWingLevelAttr`：本模块只补“所有拥有翼的B属性减去当前原生已穿戴翼B属性”，避免双加；原生已完成的两列等级B属性也不再重复计算。额外当前列由本模块应用。GetPow末尾只加一次本模块Power。不要另外再叠同一套旧Lua时装/翼属性。

## 可调默认

`wing_skill_defaults.txt`是用户明确授权的重建默认，不是原服公式。部署到`runtime/bin/commonconfig/setting/`，启动GS的工作目录应是`runtime/bin`。解析未知键、非法数字、溢出、负数、超界及持续时间大于周期时，整文件拒绝并保留内置相同默认；启动日志说明。正常重启后生效。

- 荡魔：10000ms一个周期，前5000ms增伤，普通怪+5%、显式赤月血肉模板+15%。白名单为当前`Nt_Mst_Mir_Dg11`的血僵尸/血巨人/双头血魔/双头金刚11个实际模板，已人工重建且可编辑；不按地图全NPC判断，排除宠物和不产出怪物。
- 涅槃：最大生命30%护盾，10秒。
- 烈阳：6羽，每秒最多一次，本击+10%；3秒后按施法者当时主属性上限10%×1..6层结算，追加层时重置倒计时。
- 帝皇：12秒移动速度提升16%、双防0..10、主属性0..5，并持续驱散自身减速。原生速度属性存每步耗时，按倒数换算B=-1380（约为1/1.16），不能直接减1600误成约19%加速。CD沿当前spell120000ms。

## 公共插入点（主任务统一整合）

1. 主gameworld CMake加入`object/ws_appearance_runtime.cpp`。公共头`message_handler.h`中的`DoWsAppearance`声明已由主任务添加，定义在本模块。
2. Gate：ClientPacketSize(906)=0，ReferenceMessageSizeTable(907)=-1。DecodeInbound先调用`DecodeAppearanceInbound`；EncodeOutbound先调用`EncodeAppearanceCarrier`，只在Unsupported时继续其他511模块。Gate和完整协议测试加入`ws_appearance_protocol.cpp`。
3. GS的native511命令906分支：`appearance::Handle(role,p+6,size-6)`，失败走正常错误回执。不要把原生当前编号直接落入旧协议分支。
4. `item_bag.cpp`已通过_Satisfied/原生冷却后、Lua前：
   ```cpp
   int result=errItemCannotUse;
   if(cqyh::appearance::ActivateItem(m_pOwner,item->m_pTemplate->m_nTemplateID,result)){
       if(result==errSuccess){_OnUseItemSuccess(conslot,itemslot,item);CCliMessageHandler::GetInstance().DoSaveRole(m_pOwner,FALSE);}
       return result;
   }
   ```
   这里覆盖26个真实幻翼和96个真实Couture；消费后才正常保存，不能在消费前先保存。
5. Role Init/UnInit调用`Forget(this)`；所有角色变量加载并完成原生翼属性后调用`Refresh(this)`；角色每帧调用`Refresh(this)`（内部每秒一次）。GetPow加`Power(this)`。进场后`Sync(role)`；每次给观察者发出真实角色外观后`SyncTo(subject,viewer)`。原生DoWingInfo之后补`Sync(role)`，确保新激活的收藏属性同步；不要在本模块DoWsAppearance内部再回调Sync造成递归。
6. 角色普通技能准备的授权检查中，27128/33/36调用`CanCast(role,id)`；不满足返回正常使用条件不足。`CSpellInstance::DoEffect`已通过原生目标/资源检查、真正执行OnCast的地方调用`Cast(role,GetID())`。不能在网络请求入口就发技能Buff，也不能绕过原生CD。
7. CBullet伤害防御完成、原有天赋Outgoing附近加入`Outgoing(this)`；目标入伤原有天赋Incoming附近加入`Incoming(this)`。实际ChangeHp后把`hpBefore-targetHp`交`AppliedDamage(this,actual)`。魔法闪避判断现有hit中加入`MagicHit(poCaster)`；不要再重复添加HolyMaximum（Outgoing已经包含时装/翼圣伤）。
8. `CAuraInstance::OnTimeup`执行节点前调用`AuraTimeup(this,pChar)`。2578/79/27135候选原生节点均0，由模块实际处理伤害，不再附加重复DotEffect节点。

## 当前客户端桥

`SwvenAppearanceCodec.cs`是独立源码候选，未写实际launcher Runtime。上行真实边界及XOR解码后先TryUp；它把293/294/295/296/297/523/524包进906并按旧链XOR。

下行普通Gameplay转换前先TryDown处理907。392/393返回的是RSA明文，须调用本轮`codec.SignFrame(op,payload)`，不再做普通XOR；419/420返回完整普通当前帧，正常从offset4 XOR129一次。不要把旧WS27当新版翼（新版27是行会）。392是28+4N、419是436+8N，所有未使用字段置0，不能复制记录中的随机填充或第三方角色状态。

## 候选生成和检查

生成器`generate.py`、`generate-wings.py`来自当前解出config生成静态表；`stage-native.py BASE_SETTING DEST_SETTING`从最终运行基线重生数据候选。默认输出audit/native-candidate。它保留原MDF全部节点字节，仅尾增4节点；Aura仅追加18行；spell/var/progress仅定点变更27128/33/36行。三主动OnCast清0是因为其原客户端MDF索引不属于当前服务端，真正执行在上述C++Cast钩子。不要把旧整表复制覆盖后来更新的配置，需用生成器对最终基线重生后核对candidate-sha256.json。

当前已做生产参数/Zs、边界和策略解析检查；GUI、真实耗材与重登验收仍由用户进行。尚无本任务的共享构建、实际部署或远程操作。

## MDF生成修正记录

首轮本地真实启动暴露了生成器错误：v4参数的首个int32是`nXType`，不是常量值。旧生成器把18/10000直接放在此处，导致生产`CModifierTree::_CheckNode`拒绝，GS退出。列数/长度检查不能证明加载器可读；旧候选不能发布。

已改为`nXType=mxtUseNone(0)`，随后1024字节写以NUL结束的十进制常量文本。生成器强制检查三个参数、所有指针、类型、函数键、常量范围与节点链；另有`prepare-loader-check.py`提取当前生产`_CheckNode/_CheckConditionNode`原文并使用真实`modifier_file_def.h`结构和函数表rollback标志进行独立编译执行。4个新增节点通过，旧坏样本被拒绝；旧18821节点字节保持。实际GS重新启动结果以主任务记录为准，不把这些检查等同游戏内验收。

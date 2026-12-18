# 妖术弹零持久动作资源修复（2026-12-13）

**后续实机反馈：v60用户实机确认补UM动作引用仍未解决零持久妖术弹无动作；下面保留的是历史候选证据，不代表该故障已修复。v61已改交最小只读prepare诊断，见Server/Tools/SwvenClientSync/SorcererBrokenWeapon/V61_DIAGNOSTIC_EVIDENCE.md。**

适用当前 swvenClassis，魔染印 rune32011/slot1，spell3201。真实角色装备及持久只读，服务端和技能包未修改。

## 生产资源证据

3201_CQ_DemonMissile 的无铭文、魔染印、Rune2、Rune3：默认武器0与武器13覆写有效 Anims 都为 Cast_DemonBall_New_1/2。男/女 YS_*_Animation_Encode 的 UM 基础姿态动作集均缺两个名字，WP_Up 则持有它们；其他技能使用的 Cast_DemonBalls、DrawingSoul_Start 等名字在基础集存在。断武器后只有妖术弹无动作与此差异吻合。AvatarListData 的 WeaponAnimSetPairs 包含0/13指向WP_Up，因此不假定服务器 GetWeaponType 必须随dur0变成0，也不改武器类型协议；修复让基础UM与持武器WP_Up都能解析原动作。

GetWeaponType native RVA1268360 从本地装备模板+0x71读取类型，空装备/模板返回0；未直接读dur。服务端 CItemBag::GetWeaponType 同样不直接读dur，3201允许0/13。服务端 LoseDur->OnUnEquip 会撤销装备属性/铭文，不应强行修真实玩家装备。最新会话日志有143->144持久回包与3201施法流量，无法从现有日志确定dur0时实际姿态。尝试实采前原PID16796已经退出，未获得动态姿态证据，因此 GUI 仍由用户验收。

## 最小修改

00025.pak 内两个成员：

- MMOContent\02_Characters\Encode\YS\YS_F_Animation_Encode.upk：UM export298 的 Sequences 从57增至59，追加同包已有引用244/265。
- MMOContent\02_Characters\Encode\YS\YS_M_Animation_Encode.upk：UM export217 的 Sequences 从58增至60，追加同包已有引用182/183。

引用均为同包 WP_Up 的 Cast_DemonBall_New_1/2。不创建动画、不改动作本身、技能组件、技能时间、伤害、冷却、攻击次数或武器类型。原3201 fallback候选已废弃，不部署其00041文件。最终候选仅00025。

## 构建与验证

审计目录 D:/1.05/compat-audit-20261213/sorcerer-broken-weapon。BuildAnimSetCandidate.cs 对照当前本地客户端生成 candidate-animset 目录的密文成员和整PAK。使用现有1536B多表密钥，不推导/修改密钥。实际F/M成员分别以已有bucket2/4解出有效UE包；这两个成员不能套通用UPK bucket5，构建先验证magic及整表置换，再按原bucket逆映射加密，逐字节验证往返。

- 全部1258个export重新加载后核对标识与对象原始体；只有两个UM.Sequences对象体改动，其他export完全一致。
- 整PAK重新打开，238个成员逐一比较：两个预期替换，236其他成员密文完全一致。
- 独立只读工具从最终整PAK再次解密、解析真实AnimSet/AnimSequence表，32条查找（4铭文×2性别×UM/WP_Up×2动作）全部可解析，WP_Up及其他AnimSet原样。
- 能确认资源配置与密文生产候选完整，未声称游戏内动作已验收。gui_verified=false，子任务未部署。

最终整PAK SHA256 A3ED098DD14C41DE3BE0B2CB5667B210DB96644F2911AF19D554663C7AB89EA3。每成员stock/new原始密文SHA和完整路径见 ANIMSET_CANDIDATE_MANIFEST.json。源PAK SHA410DEB9107925F0E212EFB9F3EE96EBF424BD81109616E05844EBDA31F8B7CF4。


# 坐骑技能、自动战斗、骑乘施法统一发布（2026-12-06）

这是供现有WS服务器直接覆盖的增量文件包，无安装脚本，不是空服新区全量包。适用于此前已安装v2运行环境及12月5日修复的服务器；保持当前 `codex/ws-sync-105` 分支、提交基线 `8518cfc5`。打包取自本地最终实际运行文件，不重新编译或启停服务，不操作远程服务器。

发布目录：`D:\1.05\releases\Mount-AutoBattle-Riding-20261206`

压缩包：`D:\1.05\releases\Mount-AutoBattle-Riding-20261206.zip`

## 服务器怎么替换

1. 在服务器控制台正常停服，等待角色保存和游戏服务退出。备份下面同名文件；不要用强杀替代正常保存。
2. 把包内 `服务端/runtime/` **内部文件**按原层级覆盖到服务器当前运行的 `runtime/`。你当前部署路径例如 `C:\CQYH2\ws-release-20261201-v2\runtime\`，不要形成 `runtime/runtime` 两层。
3. GS和本包四张技能配套表必须作为同一版本覆盖，不能只换EXE、只换MDF，或混用本轮中间候选。
4. 用原控制台正常启动，等待Game报告 `all servers are ready`、本区READY，再进入游戏。

本次服务端必需文件共10个：

```
runtime/bin/gameserver/gameserver64.exe
runtime/bin/commonconfig/setting/aura.txt
runtime/bin/commonconfig/setting/modifier_tree.mdf
runtime/bin/commonconfig/setting/spell.txt
runtime/bin/commonconfig/setting/missile.txt
runtime/bin/commonconfig/setting/ws_mount_defaults.txt
runtime/bin/commonconfig/setting/ws_mount_effects.txt
runtime/bin/commonconfig/setting/ws_mount_bleed.txt
runtime/bin/commonconfig/setting/ws_auto_battle_targets.txt
runtime/bin/commonconfig/setting/ws_auto_loot.txt
```

四张技能配套表是本地最终整表，不是几行追加。远程若另改过同名表，请先对比并保留自定义内容；合并时保持Tab列数、原编码和MDF节点引用一致。没有远程定制时直接使用本包配套版本。`ws_auto_loot.txt`是实际客户端拾取分类的配套规则；若远程已有自定义分类，需按分组/物品ID合并。

本轮没有修改协议/存档结构，不需要更换Gate、Manage或数据库。包中不含SQL、角色存档、测试账号、数据库目录、IP/端口/密码、account配置、launcher.json、console.json、item.txt或shop.txt。保留服务器已有道具、药品金币价格、玛法特权售价/天数、经验/爆率、分区及其他运营设置。`mount.txt`和`mount_power.txt`本轮未改，也不覆盖；坐骑效果修复在GS及上列技能配套文件中。

多分区按各区实际运行的runtime覆盖；若配置目录本来共享，确认其实际目标，不要更新一个无效副本。不要把本地runtime整个文件夹上传覆盖服务器。

## 客户端必须一起更新

玩家退出游戏后，将包内 `客户端/` 的两层目录覆盖完整WS客户端根目录，或按这些相对路径放进你现有的线上补丁。

```
Binaries/Win64/ws_105_visual_patch.dll
MMOGame/Config/spell.txt
MMOGame/Config/missile.txt
```

线上补丁的根路径不要带“客户端/”前缀。保留原DLL的INI及其他客户端设置。无需重发登录器，也不包含登录器JSON。

**只更新服务器，旧客户端仍可能先发下马，导致天马/灵兔技能中断。** 三个客户端文件属于同一批修复：DLL排除自动下马队列，技能表允许骑乘施放，弹道表补火径与泽国的地面效果入口。玩家更新后重新启动游戏。

## 附加启动器修复（可选）

`附加可选/账号服旧PID修复/runtime/ws_runtime.py` 是当前本地实际使用的启动器脚本，附带“已退出账号服PID被误认为外部分区占用”的修正。它不是安装程序，不会自动运行。

玩法更新不依赖这个脚本；原服务器启动正常可不覆盖。需要此修正时，在退出控制台后备份并覆盖当前runtime中的同名脚本，保留原control.py及全部配置。适用当前v2的控制接口；若服务器自行改过启动器，应先合并对应修正，避免整份退回自定义逻辑。该修正只在Win32明确确认PID不存在或进程已退出时忽略旧记录，权限被拒绝/查询失败/真实外部监听仍保留保护。

## 本包内容与数值

- 26项有定义的坐骑技能及骑乘、下马、受击、首次攻击、持续恢复、护盾、地面场、速度/属性回滚；32项未定义御兽技能的坐骑保持原有配置。
- 自动战斗优先清理合法怪物再拾取，保留他人归属过滤，极品提示物品优先重选，排除25个明确的非战斗动物模板。
- 天马45986、灵兔45878主动技能不进入“先下马再重放”队列；普通职业技能仍即时下马，骑术4587手动切换保持。

`ws_mount_defaults.txt`：玄螭、白虎、清波逐浪的明确可调默认值。`ws_mount_effects.txt`：原始数值不完整部分的重建值。它们不是官方恢复数值；现有值、来源和逐项实现详见包内参考文档。值在GS进程首次使用时读取，调整后下次正常重启生效。

白泽基础每次8点保留；成年强化通过巡狩频率及速度变化处理。天马当前传送至本角色复活城，未新增多目的地面板。龙髯火径复用火墙资源；神圣防御/穿透按已接入的原生伤害分量处理，不把全部职业特殊减伤一概删除。

## 核对及回退

最终GS SHA256：`74d82234b9314e7fa5d5507bbeb14f9acf7ef5e288b4ce8a2ad9971c43095b62`

最终客户端DLL SHA256：`bae39cd64d77118c1a539bf8c72c87df52d53b4877c937de9944f41e31707451`

所有文件的大小和SHA256见 `文件校验.json`，ZIP旁另有 `.sha256.txt`。解压后正常覆盖，不需要运行包内任何脚本。

本地最终版本已实际部署并READY；编译、定向调度检查和表加载证据已记录。打包只核对文件/哈希/ZIP完整性，不重复既有技能矩阵，不代替用户逐项游戏验收。打包也未重启本地或远程服务。

回退先正常停服，再将本次备份的GS及四张技能配套表成套恢复；客户端三个文件使用同一版本的备份。不要只回滚MDF或混用不同时期EXE。新增可调配置可保留作记录，使用对应版本说明判断是否读取；本包不要求恢复或清空数据库。

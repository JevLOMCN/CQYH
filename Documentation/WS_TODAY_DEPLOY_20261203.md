# 2026-12-03 今日修复汇总部署

2026-12-03 今日修复汇总部署说明（直接覆盖文件，无安装脚本）

服务器当前根目录：C:\CQYH2\ws-release-20261201-v2
这是已有服务器的更新包，不是新区初始化包，不需要清档/新建新区/导入SQL。

一、服务端和控制台
1. 提前通知玩家下线。在控制台正常关闭本区，等保存退出，再退出控制台。
2. 备份服务器上将覆盖的文件；尤其保留你在服务器自行修改的shop.txt、装备/技能表和地图刷新。包内配置是本地当前整文件，覆盖会替换同一文件里的自定义内容。
3. 把本包“服务端\runtime\bin”文件夹合并覆盖到：
   C:\CQYH2\ws-release-20261201-v2\runtime\bin
   选择合并和替换同名文件。不要先删除旧bin/runtime，未出现在包中的文件继续保留。
4. 把本包“控制台\开区管理控制台.exe”覆盖到：
   C:\CQYH2\ws-release-20261201-v2\开区管理控制台\开区管理控制台.exe
   保留原console.json、zones.json及所有配套目录，只换EXE。
5. 打开控制台正常启动当前区，等Game报告READY，再登录验收。经验/爆率如需调整，在GM页停服状态选择并保存，再启动。

包中19个服务端文件均取自今天最后已部署的本地runtime。GS/Gate一并更新，不再从早期分包拿EXE覆盖回来。当前旧分包的地图坐标、物品脚本和部分结果包也已被后续修复取代，勿再逐包叠加。

主要覆盖范围：铭文取消等级限制、至尊自动战斗/妖师勾选辅助、攻击/宠物模式协议、特权签到配置、经验20倍上限、妖师新手武器销售、比奇老兵入口592/782、三爷升级与结果显示、删除满回收栏不掉线、游学者391/581及静止AI、鹏仔点185关闭自动刷新、经验丹50万/21亿上限、老兵金币每日领取、妖师空地强制普攻、碧橙七职业兑换、职业命运武器+1..7、战具穿戴/效果/面板、白泽固定群伤8。

以上是实现/部署范围，并非全部已经由玩家验收。图像验证码来源、半兽人营帐手动近战卡位、龙髯黑格的唯一根因未完成，不把可选图标回退计作已解决黑格。

二、客户端NPC资源（每位玩家都需要）
这个补丁用于关闭玛法游学者的翻滚等特殊待机；NPC位置/隐藏仍由服务端SCN决定。
1. 完全退出游戏和登录器，确保MMOGame-Win64-Shipping.exe已退出。此前自动覆盖曾因游戏占用UPK失败。
2. 备份客户端原文件，然后把本包“客户端\MMOGame”合并覆盖到玩家自己的游戏根目录。
   例如本机游戏根目录：D:\WSCY\CQYH_无双\CQYH_无双
3. 最终文件路径必须为：
   游戏根目录\MMOGame\CookedPC\MMOContent\08_NPCTemplate\NPC\Npc_Com\Nt_Npc_Com_Act02.upk
   不要多套一层MMOGame，不要放到服务端runtime/bin/commonconfig。
4. 重新打开登录器和游戏。仅服务器重启不会刷新玩家进程已加载的旧UPK。
5. 给其他玩家发同一客户端资源补丁；放在服务器磁盘上不会自动更新到玩家电脑。若通过你现有线上补丁系统分发，包内相对路径保持MMOGame开头，并用现有打包工具生成发布清单。

三、可选：龙髯图标回退
“客户端-龙髯图标回退（可选）”中的MMOGame/Config/item.txt与item_fast.txt，只对39111的DisplayIcon采用既有通用坐骑图标。它是图标回退，未证明是黑格根因。
如果你/玩家的客户端物品表另有定制，合并39111的DisplayIcon字段而不是整表覆盖。NPC资源补丁不依赖这两个可选文件；不需要为了NPC更新这两张物品表。

四、更新后保留的配置和数据
包内不含数据库、账号服配置、launcher.json、端口/IP、分区账号密钥、console.json、zones.json或服务器日志。
原服务器IP和分区配置继续使用，按上述文件夹合并即可。回滚时停止本区，恢复本次备份的同一批文件；不要混用只回退GS或只回退Gate的组合。

五、文件清单
  服务端\runtime\bin\gameserver\gameserver64.exe
  服务端\runtime\bin\gateserver\gateserver64.exe
  服务端\runtime\bin\commonconfig\setting\shop.txt
  服务端\runtime\bin\commonconfig\setting\item_armor.txt
  服务端\runtime\bin\commonconfig\setting\spell_var.txt
  服务端\runtime\bin\commonconfig\setting\new_ai.txt
  服务端\runtime\bin\commonconfig\setting\ws_auto_loot.txt
  服务端\runtime\bin\commonconfig\setting\ws_privilege_rewards.txt
  服务端\runtime\bin\commonconfig\scene\MirPb01\MirPb01.scn
  服务端\runtime\bin\commonconfig\scene\Mir_Dg05\Mir_Dg05.scn
  服务端\runtime\bin\commonconfig\script\item\main.lua
  服务端\runtime\bin\commonconfig\script\item\ws_destiny.lua
  服务端\runtime\bin\commonconfig\script\item\ws_double_exp.lua
  服务端\runtime\bin\commonconfig\script\stringtable\stringtable.lh
  服务端\runtime\bin\commonconfig\script\newai\6192\main.lua
  服务端\runtime\bin\commonconfig\script\newai\6192\main.uh
  服务端\runtime\bin\commonconfig\script\newai\6192\ws_exchange.lua
  服务端\runtime\bin\commonconfig\script\newai\6798\main.lua
  服务端\runtime\bin\commonconfig\script\newai\6798\main.uh
  客户端\MMOGame\CookedPC\MMOContent\08_NPCTemplate\NPC\Npc_Com\Nt_Npc_Com_Act02.upk
  客户端-龙髯图标回退（可选）\MMOGame\Config\item.txt
  客户端-龙髯图标回退（可选）\MMOGame\Config\item_fast.txt
  控制台\开区管理控制台.exe


SHA256与来源见汇总包manifest.json。本次只整理复制候选文件，没有停止本地或远程服务，没有部署到远程服务器。

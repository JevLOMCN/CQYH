# 边界村角色外观延迟查询
codex/ws-sync-105，2026-12-15。地图 142，阿九 6684。StringMap_green 中「镇魔勇士」为 CrossServerModule 通用名称。附近无同名 NPC。未确认玩家截图对象身份，gui_verified=false。
在独立本地服测试两个临时角色。旧版角色离开后请求 WS19 仍收到 WS64，离线后请求无回应。修改 move_handler.cpp 后，超出相邻九区域、不同场景、隐藏或已离线的其他角色改为仅向查询方返回 WS62。重回视野正常返回 WS64。village3.log 和 village4.log 位于 D:/1.05/compat-audit-20261215/questfix。两角色保存清理通过。本地已停服，未更新远端。
统一更新包 v2 合并原有更新包和启动修复包，仅另替换 gameserver64.exe。若已更新前两包，正常停服后备份并仅替换此程序，回退用原文件。

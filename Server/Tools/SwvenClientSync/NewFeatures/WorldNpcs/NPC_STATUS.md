# 地图NPC缺失组合逐项处理

| 地图 | 模板 | 名称 | 状态 | 原因 |
|---|---|---|---|---|
| 185 | 6105 | 富贵兽 | preserved_inactive_or_conditional | Authored SCN already contains this template with autoSpawn=0; do not bypass scene/quest activation |
| 223 | 6804 | 老吉 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 224 | 6804 | 老吉 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 225 | 6804 | 老吉 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 226 | 6099 | 冥海裂隙 | conditional_scene_object | Client zero-body non-service object (door/trophy) has no native lifecycle; do not turn it into a permanent NPC |
| 226 | 6804 | 老吉 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 226 | 6100 | 霓涟 | terrain_mismatch | Authored GMI height differs from current native PHX by more than1024cm |
| 72 | 6804 | 老吉 | dynamic_scene | Scene type 2 / InitLineCount=1 requires its own event/instance lifecycle |
| 78 | 6923 | 沙城旗帜传送 | dynamic_scene | Scene type 2 / InitLineCount=0 requires its own event/instance lifecycle |
| 84 | 6295 | 至法尊殿 | preserved_inactive_or_conditional | Authored SCN already contains this template with autoSpawn=0; do not bypass scene/quest activation |
| 84 | 6296 | 至道祖殿 | preserved_inactive_or_conditional | Authored SCN already contains this template with autoSpawn=0; do not bypass scene/quest activation |
| 84 | 6297 | 传送 | preserved_inactive_or_conditional | Authored SCN already contains this template with autoSpawn=0; do not bypass scene/quest activation |
| 79 | 2331 | 安全区 | preserved_inactive_or_conditional | Authored SCN already contains this template with autoSpawn=0; do not bypass scene/quest activation |
| 87 | 6364 | 天眼 | preserved_inactive_or_conditional | Authored SCN already contains this template with autoSpawn=0; do not bypass scene/quest activation |
| 87 | 6804 | 老吉 | dynamic_scene | Scene type 1 / InitLineCount=0 requires its own event/instance lifecycle |
| 89 | 6721 | 容剑 | missing_native_map | No native scene template exists; map migration required |
| 89 | 6720 | 影笑 | missing_native_map | No native scene template exists; map migration required |
| 89 | 6719 | 红芸 | missing_native_map | No native scene template exists; map migration required |
| 89 | 6792 | 史万千 | missing_native_map | No native scene template exists; map migration required |
| 89 | 6718 | 百师 | missing_native_map | No native scene template exists; map migration required |
| 254 | 9647 | 传送使者 | preserved_inactive_or_conditional | Authored SCN already contains this template with autoSpawn=0; do not bypass scene/quest activation |
| 151 | 6064 | 皇室宝库刷BOSS | preserved_inactive_or_conditional | Authored SCN already contains this template with autoSpawn=0; do not bypass scene/quest activation |
| 152 | 6923 | 沙城旗帜传送 | conditional_service_missing_native_logic | Flag battlefield teleport has no native template/war activation logic; an idle NPC would misrepresent the service |
| 152 | 8612 | 沙巴克弓箭手 | preserved_inactive_or_conditional | Authored SCN already contains this template with autoSpawn=0; do not bypass scene/quest activation |
| 152 | 8613 | 透明计数怪 | preserved_inactive_or_conditional | Authored SCN already contains this template with autoSpawn=0; do not bypass scene/quest activation |
| 152 | 8617 | 沙巴克公告牌 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 152 | 6200 | 李药师 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 152 | 6266 | 裁判 | version_gated | HideInVersion=8; actual running version has not been verified |
| 152 | 6919 | 沙城老兵 | preserved_inactive_or_conditional | Authored SCN already contains this template with autoSpawn=0; do not bypass scene/quest activation |
| 148 | 7178 | 虾老大 | existing_function_alias | Same displayed NPC already active under an existing server template; preserve its business and avoid a duplicate |
| 201 | 7178 | 虾老大 | existing_function_alias | Same displayed NPC already active under an existing server template; preserve its business and avoid a duplicate |
| 171 | 6150 | 无为 | preserved_inactive_or_conditional | Authored SCN already contains this template with autoSpawn=0; do not bypass scene/quest activation |
| 187 | 7122 | 赤月通驿 | terrain_mismatch | Authored GMI height differs from current native PHX by more than1024cm |
| 195 | 6175 | 白十一 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 195 | 6176 | 幽妹 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 197 | 7121 | 香菇 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 232 | 7123 | 魔龙通驿 | terrain_mismatch | Authored GMI height differs from current native PHX by more than1024cm |
| 244 | 7121 | 香菇 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 233 | 7123 | 魔龙通驿 | terrain_mismatch | Authored GMI height differs from current native PHX by more than1024cm |
| 238 | 9326 | 魔龙殿传送门 | preserved_inactive_or_conditional | Authored SCN already contains this template with autoSpawn=0; do not bypass scene/quest activation |
| 93 | 6931 | 船老大 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 93 | 6591 | 船夫 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 127 | 6864 | 沙万 | version_gated | HideInVersion=8; actual running version has not been verified |
| 127 | 6909 | 龙漠 | dynamic_scene | Scene type 7 / InitLineCount=1 requires its own event/instance lifecycle |
| 127 | 6894 | 福伯 | dynamic_scene | Scene type 7 / InitLineCount=1 requires its own event/instance lifecycle |
| 127 | 6728 | 麦家铺子 | dynamic_scene | Scene type 7 / InitLineCount=1 requires its own event/instance lifecycle |
| 127 | 6063 | 公会妖兽刷怪 | hidden_system_actor | Client HideHUDName is enabled; not a visible service NPC |
| 228 | 6062 | 温泉刷怪 | hidden_system_actor | Client HideHUDName is enabled; not a visible service NPC |
| 147 | 7119 | 玛法通驿 | preserved_user_hidden | User explicitly hid this Mongchon actor; never recreate it |
| 147 | 6575 | 曹叔 | version_gated | HideInVersion=8; actual running version has not been verified |
| 147 | 8491 | 白泽 | hidden_system_actor | Client HideHUDName is enabled; not a visible service NPC |
| 147 | 8490 | 紫晶蝎 | hidden_system_actor | Client HideHUDName is enabled; not a visible service NPC |
| 147 | 7001 | 雕爷 | version_gated | HideInVersion=8; actual running version has not been verified |
| 147 | 9658 | 神秘学者 | version_gated | HideInVersion=8; actual running version has not been verified |
| 147 | 6574 | 史娘 | version_gated | HideInVersion=8; actual running version has not been verified |
| 147 | 8489 | 追风 | hidden_system_actor | Client HideHUDName is enabled; not a visible service NPC |
| 147 | 6441 | 游叔 | version_gated | HideInVersion=8; actual running version has not been verified |
| 147 | 4811 | 兄弟结义官 | version_gated | HideInVersion=8; actual running version has not been verified |
| 147 | 9677 | 吾宝多 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 147 | 8488 | 荀守仁 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 147 | 6162 | 姬妙手 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 147 | 6242 | 哨探 | version_gated | HideInVersion=8; actual running version has not been verified |
| 147 | 6252 | 游吟诗人 | version_gated | HideInVersion=8; actual running version has not been verified |
| 147 | 6307 | 公会通缉 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 147 | 6192 | 碧橙 | version_gated | HideInVersion=8; actual running version has not been verified |
| 147 | 6988 | 玛法祭司 | version_gated | HideInVersion=16; actual running version has not been verified |
| 147 | 6311 | 活动大使 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 50 | 8228 | 武尊 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 102 | 6596 | 船夫 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 102 | 9658 | 神秘学者 | version_gated | HideInVersion=8; actual running version has not been verified |
| 102 | 7001 | 雕爷 | version_gated | HideInVersion=8; actual running version has not been verified |
| 102 | 6621 | 鹫尔 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 102 | 6783 | 老沙 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 102 | 8231 | 女武师 | preserved_inactive_or_conditional | Authored SCN already contains this template with autoSpawn=0; do not bypass scene/quest activation |
| 102 | 6930 | 参事 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 102 | 6441 | 游叔 | version_gated | HideInVersion=8; actual running version has not been verified |
| 102 | 6650 | 炼狱看守 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 102 | 6988 | 玛法祭司 | version_gated | HideInVersion=16; actual running version has not been verified |
| 144 | 8470 | 流浪武士 | preserved_inactive_or_conditional | Authored SCN already contains this template with autoSpawn=0; do not bypass scene/quest activation |
| 156 | 6407 | 天外奇石 | terrain_mismatch | authored PHX cell is blocked |
| 143 | 6575 | 曹叔 | version_gated | HideInVersion=8; actual running version has not been verified |
| 143 | 6574 | 史娘 | version_gated | HideInVersion=8; actual running version has not been verified |
| 143 | 4825 | 阿良 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 143 | 6441 | 游叔 | version_gated | HideInVersion=8; actual running version has not been verified |
| 143 | 4826 | 阿彩 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 143 | 9658 | 神秘学者 | version_gated | HideInVersion=8; actual running version has not been verified |
| 143 | 7167 | 地脉使者 | version_gated | HideInVersion=24; actual running version has not been verified |
| 143 | 7001 | 雕爷 | version_gated | HideInVersion=8; actual running version has not been verified |
| 143 | 6535 | 屠龙之证 | conditional_scene_object | Client zero-body non-service object (door/trophy) has no native lifecycle; do not turn it into a permanent NPC |
| 143 | 4818 | 月老 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 143 | 6307 | 公会通缉 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 143 | 6162 | 姬妙手 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 143 | 6245 | 紫伊 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 143 | 6988 | 玛法祭司 | version_gated | HideInVersion=16; actual running version has not been verified |
| 143 | 6708 | 比奇挑夫 | preserved_inactive_or_conditional | Authored SCN already contains this template with autoSpawn=0; do not bypass scene/quest activation |
| 143 | 6711 | 信差 | preserved_inactive_or_conditional | Authored SCN already contains this template with autoSpawn=0; do not bypass scene/quest activation |
| 143 | 6660 | 比奇杂货商 | terrain_mismatch | authored PHX cell is blocked |
| 143 | 6192 | 碧橙 | version_gated | HideInVersion=8; actual running version has not been verified |
| 143 | 6324 | 智瑗 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 143 | 6252 | 游吟诗人 | version_gated | HideInVersion=8; actual running version has not been verified |
| 143 | 6242 | 哨探 | version_gated | HideInVersion=8; actual running version has not been verified |
| 143 | 6311 | 活动大使 | candidate_added | Unconditional visible authored service NPC; no active or inactive template already on map |
| 143 | 4811 | 兄弟结义官 | version_gated | HideInVersion=8; actual running version has not been verified |

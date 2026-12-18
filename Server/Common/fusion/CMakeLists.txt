# fusion - translated from fusion.vcxproj (Release|x64 / Debug|x64 settings).
# The source list is explicit on purpose; add new files here.

add_library(fusion STATIC
    src/data/achievement_data.cpp
    src/data/activity_reward_data.cpp
    src/data/adventure_data.cpp
    src/data/ai_data.cpp
    src/data/attr_conversion_data.cpp
    src/data/attribute_data.cpp
    src/data/attribute_pool_data.cpp
    src/data/aura_data.cpp
    src/data/black_market_data.cpp
    src/data/checkin_data.cpp
    src/data/circle_quest_data.cpp
    src/data/compose_data.cpp
    src/data/decompose_data.cpp
    src/data/doodad_data.cpp
    src/data/drop_group_data.cpp
    src/data/dungeon_data.cpp
    src/data/gamble_data.cpp
    src/data/gm_log_note.cpp
    src/data/guild_achievement_cdtn.cpp
    src/data/guild_achievement.cpp
    src/data/guild_activity.cpp
    src/data/guild_building_data.cpp
    src/data/guild_dungeon_data.cpp
    src/data/guild_welfare_data.cpp
    src/data/hero_attr_data.cpp
    src/data/init_reputation_data.cpp
    src/data/item_data.cpp
    src/data/level_damage_mod_data.cpp
    src/data/level_data.cpp
    src/data/mail_template_data.cpp
    src/data/master_gift.cpp
    src/data/missile_data.cpp
    src/data/money_data.cpp
    src/data/mount_data.cpp
    src/data/wings_data.cpp
    src/data/npc_data.cpp
    src/data/npc_relation_data.cpp
    src/data/pk_drop_count_data.cpp
    src/data/pk_drop_rate_data.cpp
    src/data/quest_data.cpp
    src/data/refine_data.cpp
    src/data/role_relation_data.cpp
    src/data/rune_data.cpp
    src/data/scene_data.cpp
    src/data/set_data.cpp
    src/data/shop_data.cpp
    src/data/soul_data.cpp
    src/data/spell_data.cpp
    src/data/spirit_data.cpp
    src/data/title_data.cpp
    src/enum_string.cpp
    src/fusion.cpp
    src/global_config.cpp
    src/global_data_manager.cpp
    src/kill_npc_quest_data.cpp
    src/npc_pattern.cpp
    src/pet_data.cpp
    src/read_data_helper.cpp
    src/role_db_base_data_conv.cpp
    src/script/sol_common.cpp
    src/script/sol_data_manager.cpp
    src/script/sol_enum.cpp
    src/script/sol_enumstr.cpp
    src/script/sol_global_config.cpp
    src/script/sol_guild_config.cpp
    src/script/sol_guild_def.cpp
    src/script/sol_string_table.cpp
    src/script/bindings/config/asimov_bindings.cpp
    src/script/bindings/config/game_world_bindings.cpp
    src/script/bindings/config/global_bindings.cpp
    src/script/bindings/config/guard_bindings.cpp
    src/script/bindings/config/guild_bindings.cpp
    src/script/bindings/config/mt_bindings.cpp
    src/script/bindings/config/new_role_bindings.cpp
    src/script/bindings/config/obj_pool_bindings.cpp
    src/script/bindings/config/server_bindings.cpp
    src/script/bindings/data/achievement_bindings.cpp
    src/script/bindings/data/ai_bindings.cpp
    src/script/bindings/data/attr_conversion_bindings.cpp
    src/script/bindings/data/attribute_bindings.cpp
    src/script/bindings/data/aura_bindings.cpp
    src/script/bindings/data/doodad_bindings.cpp
    src/script/bindings/data/guild_activity_bindings.cpp
    src/script/bindings/data/guild_building_bindings.cpp
    src/script/bindings/data/init_reputation_bindings.cpp
    src/script/bindings/data/item_bindings.cpp
    src/script/bindings/data/level_bindings.cpp
    src/script/bindings/data/mail_template_bindings.cpp
    src/script/bindings/data/missile_bindings.cpp
    src/script/bindings/data/npc_bindings.cpp
    src/script/bindings/data/npc_relation_bindings.cpp
    src/script/bindings/data/pet_bindings.cpp
    src/script/bindings/data/quest_bindings.cpp
    src/script/bindings/data/role_relation_bindings.cpp
    src/script/bindings/data/scene_bindings.cpp
    src/script/bindings/data/shop_bindings.cpp
    src/script/bindings/data/soul_bindings.cpp
    src/script/bindings/data/spell_bindings.cpp
    src/script/bindings/data/title_bindings.cpp
    src/script/bindings/definitions/achievement_bindings.cpp
    src/script/bindings/definitions/adventure_bindings.cpp
    src/script/bindings/definitions/ai_bindings.cpp
    src/script/bindings/definitions/attribute_bindings.cpp
    src/script/bindings/definitions/aura_bindings.cpp
    src/script/bindings/definitions/char_bindings.cpp
    src/script/bindings/definitions/chat_bindings.cpp
    src/script/bindings/definitions/doodad_bindings.cpp
    src/script/bindings/definitions/error_bindings.cpp
    src/script/bindings/definitions/exchange_bindings.cpp
    src/script/bindings/definitions/friend_bindings.cpp
    src/script/bindings/definitions/gm_svr_bindings.cpp
    src/script/bindings/definitions/grid_bindings.cpp
    src/script/bindings/definitions/guild_bindings.cpp
    src/script/bindings/definitions/id_bindings.cpp
    src/script/bindings/definitions/item_bindings.cpp
    src/script/bindings/definitions/master_bindings.cpp
    src/script/bindings/definitions/missile_bindings.cpp
    src/script/bindings/definitions/modifier_bindings.cpp
    src/script/bindings/definitions/money_bindings.cpp
    src/script/bindings/definitions/npc_bindings.cpp
    src/script/bindings/definitions/quest_bindings.cpp
    src/script/bindings/definitions/queue_match_bindings.cpp
    src/script/bindings/definitions/role_bindings.cpp
    src/script/bindings/definitions/scene_bindings.cpp
    src/script/bindings/definitions/scene_file_bindings.cpp
    src/script/bindings/definitions/server_bindings.cpp
    src/script/bindings/definitions/spell_bindings.cpp
    src/script/bindings/definitions/team_bindings.cpp
    src/script/bindings/definitions/variable_bindings.cpp
    src/script/bindings/support/log_bindings.cpp
    src/script/bindings/registration.h
    src/stdafx.cpp
)

cqyh_target_defaults(fusion)
target_compile_definitions(fusion PRIVATE CQYH_WS_QUEST_COMPAT=1)
cqyh_use_pch(fusion ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_include_directories(fusion PRIVATE
    ${CQYH_SERVER_DIR}/Common/fusion/inc
    ${CQYH_SERVER_DIR}/Common/define
    ${CQYH_SERVER_DIR}/NewServer/inc/baselib
    ${CQYH_SERVER_DIR}/NewServer/3rd/lua/include
    ${CQYH_SERVER_DIR}/NewServer/3rd/zlib
)


target_link_libraries(fusion PUBLIC cqyh::sol2)

# Mirror the feature folders in Visual Studio's generated solution.
get_target_property(_fusion_binding_sources fusion SOURCES)
list(FILTER _fusion_binding_sources INCLUDE REGEX "^src/script/bindings/")
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}/src/script/bindings"
    PREFIX "Lua bindings" FILES ${_fusion_binding_sources})

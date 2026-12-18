# manageserver - translated from manageserver.vcxproj (Release|x64 / Debug|x64 settings).
# The source list is explicit on purpose; add new files here.

add_executable(manageserver
    application_mgr.cpp
    arena/arena_mgr.cpp
    commerce/ws_gmm.cpp
    auction/auction_mgr.cpp
    auction/auction_thread.cpp
    award/award_mgr.cpp
    blackmarket/ms_black_market_mgr.cpp
    chat/ms_chat.cpp
    client/user.cpp
    client/usermgr.cpp
    data/activity_data.cpp
    data/arena_data.cpp
    data/ms_post_process_data.cpp
    db/db_operation.cpp
    db/ms_sql_stmt_list.cpp
    db/ms_worker_thread.cpp
    db/pre_save_list.cpp
    db/prep_stmt.cpp
    drop/ms_drop_mgr.cpp
    exchange/exchange_history.cpp
    exchange/exchange_mgr.cpp
    exchange/exchange_orders.cpp
    fcm/fcm.cpp
    gm/gm_manager.cpp
    gs_info_mgr.cpp
    gs_rsakey_mgr.cpp
    guild/guild_storage.cpp
    guild/load_guild_v_1.cpp
    guild/load_guild_v_2.cpp
    guild/load_guild_v_3.cpp
    guild/load_guild_v_4.cpp
    guild/load_guild_v_5.cpp
    guild/load_guild.cpp
    guild/ms_guild_achi_mgr.cpp
    guild/ms_guild_member.cpp
    guild/ms_guild_mgr.cpp
    guild/ms_guild.cpp
    guild/save_guild.cpp
    mail/mail_mgr.cpp
    manageserver.cpp
    master/master_mgr.cpp
    message_handle_bs.cpp
    message_handler_client.cpp
    message_handler_db.cpp
    message_handler_dl.cpp
    message_handler_gm.cpp
    message_handler_gs.cpp
    message_handler_gt.cpp
    message_handler_ls.cpp
    message_handler_master.cpp
    message_handler.cpp
    ms_adventure.cpp
    ms_guild_handler.cpp
    ms_session_mgr.cpp
    onlinerole/online_role_data_mgr.cpp
    onlinerole/online_role_data.cpp
    queuematch/battlequeuemgr.cpp
    ranklist/ranklist.cpp
    real_money_shop/oa_bill_mgr.cpp
    real_money_shop/real_money_shop_data.cpp
    real_money_shop/real_money_shop.cpp
    role_data_mgr.cpp
    role_data.cpp
    scene/scenemgr.cpp
    script/ms_script_func.cpp
    script/sol_arena_mgr.cpp
    script/sol_chat_def.cpp
    script/sol_common.cpp
    script/sol_error_def.cpp
    script/sol_master_mgr.cpp
    script/sol_ms_chat.cpp
    script/sol_ms_guild_member.cpp
    script/sol_ms_guild_mgr.cpp
    script/sol_ms_guild.cpp
    script/sol_online_role_data.cpp
    script/sol_ranklist.cpp
    script/sol_role_data_mgr.cpp
    script/sol_role_data.cpp
    script/sol_string_table.cpp
    script/sol_user.cpp
    server_var.cpp
    script/bindings/definitions/error_bindings.cpp
    script/bindings/registration.h
    stdafx.cpp
    team/ms_team_mgr.h.cpp
    team/team.cpp
    timer/time_trigger.cpp
    timer/timermgr.cpp
)

cqyh_target_defaults(manageserver EXECUTABLE)
cqyh_use_pch(manageserver ${CMAKE_CURRENT_SOURCE_DIR})

target_include_directories(manageserver PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CQYH_SERVER_DIR}/NewServer/inc
    ${CQYH_SERVER_DIR}/NewServer/inc/baselib
    ${CQYH_SERVER_DIR}/NewServer/inc/gameworld
    ${CQYH_SERVER_DIR}/NewServer/inc/net
    ${CQYH_SERVER_DIR}/NewServer/inc/gm
    ${CQYH_SERVER_DIR}/Common/fusion/inc
    ${CQYH_SERVER_DIR}/Common/message
    ${CQYH_SERVER_DIR}/Common/define
    ${CQYH_SERVER_DIR}/NewServer/3rd/lua/src
    ${CQYH_SERVER_DIR}/NewServer/3rd/zlib
    ${CQYH_SERVER_DIR}/NewServer/3rd/sdobase/include
    ${CQYH_SERVER_DIR}/NewServer/3rd/fcm/include
)
target_compile_definitions(manageserver PRIVATE
    WIN32_LEAN_AND_MEAN
    _CRT_SECURE_NO_DEPRECATE
)
target_link_libraries(manageserver PRIVATE
    baselib
    cqyh::lua
    cqyh::sol2
    cqyh::mysql
    cqyh::zlib
    cqyh::sdobase
    cqyh::fcm
    fusion
    cqyh::net
    cqyh::syslibs
)
cqyh_server_output(manageserver manageserver64)


get_target_property(_binding_sources manageserver SOURCES)
list(FILTER _binding_sources INCLUDE REGEX "^script/bindings/")
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}/script/bindings"
    PREFIX "Lua bindings" FILES ${_binding_sources})

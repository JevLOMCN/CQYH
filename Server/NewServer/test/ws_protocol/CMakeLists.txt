add_executable(test_ws_protocol test_ws_protocol.cpp ../../src/gateserver/ws_protocol.cpp ../../src/gateserver/ws_ui_protocol.cpp ../../src/gateserver/ws_chat_protocol.cpp ../../src/gateserver/ws_route_protocol.cpp ../../src/gateserver/ws_combat_protocol.cpp ../../src/gateserver/ws_shop_protocol.cpp ../../src/gateserver/ws_inventory_protocol.cpp ../../src/gateserver/ws_money_protocol.cpp ../../src/gateserver/ws_role_detail_protocol.cpp ../../src/gateserver/ws_quest_protocol.cpp ../../src/gateserver/ws_reputation_protocol.cpp ../../src/gateserver/ws_teleport_protocol.cpp ../../src/gateserver/ws_cinematic_protocol.cpp ../../src/gateserver/ws_doodad_protocol.cpp ../../src/gateserver/ws_drop_protocol.cpp ../../src/gateserver/ws_role_lifecycle_protocol.cpp ../../src/gateserver/ws_mount_protocol.cpp ../../src/gateserver/ws_commerce_protocol.cpp ../../src/gateserver/ws_talent_protocol.cpp ../../src/gateserver/ws_privilege_protocol.cpp ../../src/gateserver/ws_appearance_protocol.cpp)
cqyh_target_defaults(test_ws_protocol)
target_compile_definitions(test_ws_protocol PRIVATE NOMINMAX)
target_include_directories(test_ws_protocol PRIVATE
    "${CQYH_SERVER_DIR}/Common/message" "${CQYH_SERVER_DIR}/Common/define"
    "${CQYH_SERVER_DIR}/Common/fusion/inc" "${CQYH_SERVER_DIR}/NewServer/inc"
    "${CQYH_SERVER_DIR}/NewServer/inc/baselib" "${CQYH_SERVER_DIR}/NewServer/inc/net"
    "${CQYH_SERVER_DIR}/NewServer/src/gateserver" "${CQYH_SERVER_DIR}/NewServer/3rd/zlib")
target_link_libraries(test_ws_protocol PRIVATE cqyh::zlib)
add_test(NAME ws_protocol COMMAND test_ws_protocol)
set_tests_properties(ws_protocol PROPERTIES TIMEOUT 15)

add_executable(test_ws_ui_protocol test_ws_ui_protocol.cpp ../../src/gateserver/ws_ui_protocol.cpp)
cqyh_target_defaults(test_ws_ui_protocol)
target_compile_definitions(test_ws_ui_protocol PRIVATE NOMINMAX)
target_include_directories(test_ws_ui_protocol PRIVATE
    "${CQYH_SERVER_DIR}/Common/message" "${CQYH_SERVER_DIR}/Common/define"
    "${CQYH_SERVER_DIR}/Common/fusion/inc" "${CQYH_SERVER_DIR}/NewServer/inc"
    "${CQYH_SERVER_DIR}/NewServer/inc/baselib" "${CQYH_SERVER_DIR}/NewServer/inc/net"
    "${CQYH_SERVER_DIR}/NewServer/src/gateserver")
add_test(NAME ws_ui_protocol COMMAND test_ws_ui_protocol)
set_tests_properties(ws_ui_protocol PROPERTIES TIMEOUT 15)

add_executable(test_ws_player_context test_ws_player_context.cpp)
add_executable(test_ws_social_protocol test_ws_social_protocol.cpp)
cqyh_target_defaults(test_ws_social_protocol)
target_compile_definitions(test_ws_social_protocol PRIVATE NOMINMAX)
target_include_directories(test_ws_social_protocol PRIVATE
    "${CQYH_SERVER_DIR}/Common/message" "${CQYH_SERVER_DIR}/Common/define"
    "${CQYH_SERVER_DIR}/Common/fusion/inc" "${CQYH_SERVER_DIR}/NewServer/inc"
    "${CQYH_SERVER_DIR}/NewServer/inc/baselib" "${CQYH_SERVER_DIR}/NewServer/inc/net"
    "${CQYH_SERVER_DIR}/NewServer/src/gateserver")
add_test(NAME ws_social_protocol COMMAND test_ws_social_protocol)
cqyh_target_defaults(test_ws_player_context)
target_include_directories(test_ws_player_context PRIVATE "${CQYH_SERVER_DIR}/NewServer/src/gateserver")
add_test(NAME ws_player_context COMMAND test_ws_player_context)

add_executable(test_sorcerer_login_policy test_sorcerer_login_policy.cpp)
cqyh_target_defaults(test_sorcerer_login_policy)
target_include_directories(test_sorcerer_login_policy PRIVATE "${CQYH_SERVER_DIR}/NewServer/inc/gameworld")
add_test(NAME sorcerer_login_policy COMMAND test_sorcerer_login_policy)

add_executable(test_ws_guild_protocol test_ws_guild_protocol.cpp)
cqyh_target_defaults(test_ws_guild_protocol)
target_compile_definitions(test_ws_guild_protocol PRIVATE NOMINMAX)
target_include_directories(test_ws_guild_protocol PRIVATE
    "${CQYH_SERVER_DIR}/Common/message" "${CQYH_SERVER_DIR}/Common/define"
    "${CQYH_SERVER_DIR}/Common/fusion/inc" "${CQYH_SERVER_DIR}/NewServer/inc"
    "${CQYH_SERVER_DIR}/NewServer/inc/baselib" "${CQYH_SERVER_DIR}/NewServer/inc/net"
    "${CQYH_SERVER_DIR}/NewServer/src/gateserver")
add_test(NAME ws_guild_protocol COMMAND test_ws_guild_protocol)

foreach(feature IN ITEMS chat route combat shop inventory money role_detail quest reputation teleport cinematic doodad drop role_lifecycle mount)
    add_executable(test_ws_${feature}_protocol test_ws_${feature}_protocol.cpp ../../src/gateserver/ws_${feature}_protocol.cpp)
    cqyh_target_defaults(test_ws_${feature}_protocol)
    target_compile_definitions(test_ws_${feature}_protocol PRIVATE NOMINMAX)
    target_include_directories(test_ws_${feature}_protocol PRIVATE
        "${CQYH_SERVER_DIR}/Common/message" "${CQYH_SERVER_DIR}/Common/define"
        "${CQYH_SERVER_DIR}/Common/fusion/inc" "${CQYH_SERVER_DIR}/NewServer/inc"
        "${CQYH_SERVER_DIR}/NewServer/inc/baselib" "${CQYH_SERVER_DIR}/NewServer/inc/net"
        "${CQYH_SERVER_DIR}/NewServer/src/gateserver" "${CQYH_SERVER_DIR}/NewServer/3rd/zlib")
    target_link_libraries(test_ws_${feature}_protocol PRIVATE cqyh::zlib)
    add_test(NAME ws_${feature}_protocol COMMAND test_ws_${feature}_protocol)
endforeach()

add_executable(test_sorcerer_cond_switch_math test_sorcerer_cond_switch_math.cpp)
cqyh_target_defaults(test_sorcerer_cond_switch_math)
target_include_directories(test_sorcerer_cond_switch_math PRIVATE "${CQYH_SERVER_DIR}/NewServer/inc/gameworld")
add_test(NAME sorcerer_cond_switch_math COMMAND test_sorcerer_cond_switch_math)

add_executable(test_sorcerer_summon_policy test_sorcerer_summon_policy.cpp)
cqyh_target_defaults(test_sorcerer_summon_policy)
target_include_directories(test_sorcerer_summon_policy PRIVATE "${CQYH_SERVER_DIR}/NewServer/inc/gameworld")
add_test(NAME sorcerer_summon_policy COMMAND test_sorcerer_summon_policy)

add_executable(test_sorcerer_clone_policy test_sorcerer_clone_policy.cpp)
cqyh_target_defaults(test_sorcerer_clone_policy)
target_include_directories(test_sorcerer_clone_policy PRIVATE "${CQYH_SERVER_DIR}/NewServer/inc/gameworld")
add_test(NAME sorcerer_clone_policy COMMAND test_sorcerer_clone_policy)

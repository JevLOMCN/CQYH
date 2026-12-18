# gateserver - translated from gateserver.vcxproj (Release|x64 / Debug|x64 settings).
# The source list is explicit on purpose; add new files here.

add_executable(gateserver
    ws_protocol.cpp
    ws_ui_protocol.cpp
    ws_chat_protocol.cpp
    ws_route_protocol.cpp
    ws_combat_protocol.cpp
    ws_commerce_protocol.cpp
    ws_talent_protocol.cpp
    ws_privilege_protocol.cpp
    ws_appearance_protocol.cpp
    ws_shop_protocol.cpp
    ws_inventory_protocol.cpp
    ws_money_protocol.cpp
    ws_role_detail_protocol.cpp
    ws_quest_protocol.cpp
    ws_cinematic_protocol.cpp
    ws_doodad_protocol.cpp
    ws_drop_protocol.cpp
    ws_role_lifecycle_protocol.cpp
    ws_mount_protocol.cpp
    ws_reputation_protocol.cpp
    ws_teleport_protocol.cpp
    ws_connection.cpp
    external_message_handler.cpp
    gateserver.cpp
    gt_session_mgr.cpp
    internal_message_handler.cpp
    stdafx.cpp
)

cqyh_target_defaults(gateserver EXECUTABLE)
cqyh_use_pch(gateserver ${CMAKE_CURRENT_SOURCE_DIR})

target_include_directories(gateserver PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CQYH_SERVER_DIR}/NewServer/inc
    ${CQYH_SERVER_DIR}/NewServer/inc/baselib
    ${CQYH_SERVER_DIR}/NewServer/inc/net
    ${CQYH_SERVER_DIR}/Common/define
    ${CQYH_SERVER_DIR}/Common/message
    ${CQYH_SERVER_DIR}/Common/fusion/inc
    ${CQYH_SERVER_DIR}/NewServer/3rd/zlib
)
target_compile_definitions(gateserver PRIVATE
    WIN32_LEAN_AND_MEAN
    _CRT_SECURE_NO_DEPRECATE
    $<$<CONFIG:Debug>:_LOG_MESSAGE>
)
target_link_libraries(gateserver PRIVATE
    baselib
    cqyh::net
    cqyh::lua
    cqyh::sol2
    cqyh::zlib
    fusion
    $<$<PLATFORM_ID:Windows>:winhttp>
    cqyh::syslibs
)
cqyh_server_output(gateserver gateserver64)


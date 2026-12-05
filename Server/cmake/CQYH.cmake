# Shared helpers for the server build.

set(CQYH_CXX_STANDARD 23 CACHE STRING "C++ standard used for all server targets (23 or newer)")
set_property(CACHE CQYH_CXX_STANDARD PROPERTY STRINGS 23)
if(CQYH_CXX_STANDARD LESS 23)
    message(FATAL_ERROR "Server requires C++23 or newer; configure with -DCQYH_CXX_STANDARD=23")
endif()
# The sol2/Lua binding sources are heavy (up to ~1.5 GB and 20-50 s each), so scale with the machine but leave
# headroom: MSBuild builds several targets at once, each with this many compiler workers.
cmake_host_system_information(RESULT _cqyh_cores QUERY NUMBER_OF_LOGICAL_CORES)
math(EXPR _cqyh_default_mp "${_cqyh_cores} / 4")
if(_cqyh_default_mp LESS 2)
    set(_cqyh_default_mp 2)
endif()
set(CQYH_MSVC_COMPILE_PROCESSES ${_cqyh_default_mp} CACHE STRING "Maximum compiler workers per MSBuild target")

option(CQYH_OUTPUT_TO_BIN
       "Write server executables to NewServer/bin/<server>/ (where the Visual Studio projects put them and where the configs/scripts are found)"
       ON)

# ---------------------------------------------------------------------------------------------------------------------
# Defaults every server target gets. EXECUTABLE adds the _d debug suffix the old projects used (gateserver64_d.exe).
function(cqyh_target_defaults tgt)
    cmake_parse_arguments(A "EXECUTABLE;STRICT" "" "" ${ARGN})

    set_target_properties(${tgt} PROPERTIES
        CXX_STANDARD ${CQYH_CXX_STANDARD}
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
        DEBUG_POSTFIX _d)

    if(WIN32)
        # The code keys its platform #ifs on WIN32 / WIN64 (and the compiler's own macros), so provide both, as the
        # old project files did. _MBCS = "Use Multi-Byte Character Set".
        target_compile_definitions(${tgt} PRIVATE WIN32 WIN64 _MBCS)
    elseif(UNIX)
        target_compile_options(${tgt} PRIVATE -m64 -ggdb3 -Wall)
    endif()

    if(MSVC)
        file(RELATIVE_PATH cqyh_relative_source_dir "${CQYH_SERVER_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}")
        set(cqyh_conformance_option /permissive-)
        if(cqyh_relative_source_dir MATCHES "^NewServer/tools(/|$)" AND NOT A_STRICT)
            # Tools opt into strict conformance as each source migration is validated.
            set(cqyh_conformance_option /permissive)
        else()
            # Keep STL exception behavior consistent across server libraries and Asio.
            target_compile_definitions(${tgt} PRIVATE _HAS_EXCEPTIONS=1)
        endif()
        # Same switches as the old projects: no buffer security checks (/GS-), no RTTI (/GR-).
        # Compile servers and tests in standard-conforming mode.
        target_compile_options(${tgt} PRIVATE
            ${cqyh_conformance_option}
            /EHsc
            /GS- /GR-
            /MP${CQYH_MSVC_COMPILE_PROCESSES}
            # Read UTF-8 source while retaining the legacy GBK encoding of narrow string literals.
            /source-charset:utf-8 /execution-charset:gbk)
    endif()
endfunction()

# Every project uses a precompiled "stdafx.h" (the VS projects built it from stdafx.cpp with /Yc and used it with /Yu).
# The directory goes on the include path as well so sources in other directories that say #include "stdafx.h" find it.
function(cqyh_use_pch tgt dir)
    target_include_directories(${tgt} PRIVATE "${dir}")
    # Use the include path to locate the precompiled header.
    target_precompile_headers(${tgt} PRIVATE <stdafx.h>)
endfunction()

# The legacy code was written for /EHa (SEH + C++ exceptions) in baselib.
function(cqyh_use_async_exceptions tgt)
    if(MSVC)
        target_compile_options(${tgt} PRIVATE /EHa)
    endif()
endfunction()

# Output location + name for a server executable, and the runtime DLLs of imported shared libraries.
function(cqyh_server_output tgt out_name)
    set_target_properties(${tgt} PROPERTIES OUTPUT_NAME ${out_name})
    if(CQYH_OUTPUT_TO_BIN)
        set(dir "${CQYH_SERVER_DIR}/NewServer/bin/${tgt}")
        set_target_properties(${tgt} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${dir}")
        foreach(cfg DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
            set_target_properties(${tgt} PROPERTIES RUNTIME_OUTPUT_DIRECTORY_${cfg} "${dir}")
        endforeach()
        # Servers load global_config.lua, globalconfig/ etc. relative to the working directory,
        # which must be NewServer/bin rather than the per-server subfolder.
        set_target_properties(${tgt} PROPERTIES VS_DEBUGGER_WORKING_DIRECTORY "${CQYH_SERVER_DIR}/NewServer/bin")
    endif()
    cqyh_copy_runtime_dlls(${tgt})
endfunction()

function(cqyh_copy_runtime_dlls tgt)
    if(WIN32)
        add_custom_command(TARGET ${tgt} POST_BUILD
            COMMAND "${CMAKE_COMMAND}"
                "-DRUNTIME_DLLS=$<TARGET_RUNTIME_DLLS:${tgt}>"
                "-DDESTINATION=$<TARGET_FILE_DIR:${tgt}>"
                -P "${CQYH_SERVER_DIR}/cmake/CopyRuntimeDlls.cmake"
            VERBATIM)
        # Empty with the legacy MySQL 5.1 client, whose DLL goes through TARGET_RUNTIME_DLLS above.
        if(CQYH_MYSQL_RUNTIME_DLLS)
            add_custom_command(TARGET ${tgt} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CQYH_MYSQL_RUNTIME_DLLS} $<TARGET_FILE_DIR:${tgt}>
                VERBATIM)
        endif()

        # The VC++ 2013 (v120) runtime the prebuilt DLLs and executables depend on; the repo ships both flavours.
        set(redist "${CQYH_SERVER_DIR}/NewServer/bin")
        foreach(crt msvcr120 msvcp120)
            add_custom_command(TARGET ${tgt} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "$<IF:$<CONFIG:Debug>,${redist}/${crt}d.dll,${redist}/${crt}.dll>"
                    "$<TARGET_FILE_DIR:${tgt}>"
                VERBATIM)
        endforeach()

        # Vendor SDK DLLs whose import libs are linked but whose DLLs are not built here.
        get_target_property(libs ${tgt} LINK_LIBRARIES)
        if(libs MATCHES "cqyh::sdobase")
            add_custom_command(TARGET ${tgt} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${redist}/SdoBase.dll" "$<TARGET_FILE_DIR:${tgt}>"
                VERBATIM)
        endif()
        if(libs MATCHES "cqyh::fcm")
            add_custom_command(TARGET ${tgt} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${redist}/fcmsdk_X64.dll" "$<TARGET_FILE_DIR:${tgt}>"
                VERBATIM)
        endif()
    endif()
endfunction()

# CQYH Studio - WPF server management tool (C++/CLI on .NET Framework 4.8), adapted from the MIR4 "Topaz Studio".
# It does not use cqyh_add_tool: /clr is incompatible with the server defaults (/EHsc, /MP, /GR-, C++23, _MBCS),
# so this target sets its own switches. Visual Studio only; needs the "C++/CLI support" component.
#
# The XAML is not compiled into the exe: the Xaml folder is copied next to it and loaded at runtime
# (see README.md), so UI edits do not need a rebuild.

if(NOT MSVC)
    return()
endif()

set(_studio_sources
    AssemblyInfo.cpp
    CharacterData.cpp
    ClientPanel.cpp
    DbBridge.cpp
    DbBrowser.cpp
    GameData.cpp
    GmPanel.cpp
    MainWindow.cpp
    MySqlClient.cpp
    PlayerAdmin.cpp
    Program.cpp
    ServerControl.cpp
    ServerDashboard.cpp
    StudioLog.cpp
    ToolConfig.cpp)

add_executable(cqyhstudio WIN32 ${_studio_sources}
    # headers + data listed so they show up in the solution
    MainWindow.h CharacterData.h ClientPanel.h GameData.h GmPanel.h DbBridge.h DbBrowser.h MySqlClient.h PlayerAdmin.h ServerControl.h ServerDashboard.h
    StudioLog.h StudioLogNative.h StudioSettings.h ToolConfig.h
    README.md CQYHStudio.config.json)

set_target_properties(cqyhstudio PROPERTIES
    OUTPUT_NAME CQYHStudio
    COMMON_LANGUAGE_RUNTIME ""                      # /clr
    VS_DOTNET_TARGET_FRAMEWORK_VERSION v4.8
    VS_GLOBAL_Keyword ManagedCProj
    VS_GLOBAL_RootNamespace CQYHStudio
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
    DEBUG_POSTFIX ""
    FOLDER "Tools"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/NewServer/tools/cqyhstudio/$<CONFIG>"
    PDB_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/NewServer/tools/cqyhstudio/$<CONFIG>"
    VS_DEBUGGER_WORKING_DIRECTORY "${CQYH_SERVER_DIR}/NewServer/bin")

set_property(TARGET cqyhstudio PROPERTY VS_DOTNET_REFERENCES
    PresentationCore PresentationFramework System System.Core System.Data System.Windows.Forms
    System.Drawing System.Management System.ServiceProcess System.Web.Extensions System.Xaml System.Xml WindowsBase)

target_compile_definitions(cqyhstudio PRIVATE WIN32 _UNICODE UNICODE _DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR
    _SILENCE_ALL_CXX17_DEPRECATION_WARNINGS)
target_include_directories(cqyhstudio PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/rapidjson/include)
target_compile_options(cqyhstudio PRIVATE /W3 /EHa /source-charset:utf-8)
# /clr wants the DLL runtime in both configurations. CMake's default is already /MD[d]; no /MP, /GR- or /GS- here.
target_link_libraries(cqyhstudio PRIVATE cqyh::mysql)
target_link_options(cqyhstudio PRIVATE /ENTRY:main /SUBSYSTEM:WINDOWS)

# XAML loaded at runtime + default config + the MySQL runtime DLLs, next to the exe.
add_custom_command(TARGET cqyhstudio POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/Xaml" "$<TARGET_FILE_DIR:cqyhstudio>/Xaml"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/CQYHStudio.config.json" "$<TARGET_FILE_DIR:cqyhstudio>"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:cqyh::mysql>" ${CQYH_MYSQL_RUNTIME_DLLS} "$<TARGET_FILE_DIR:cqyhstudio>"
    VERBATIM)
#pragma once
#include <string>

// =============================================================================
// CQYHStudio - ToolConfig
//
// Persistent settings for the studio, stored as JSON in
// CQYHStudio.config.json next to the executable. This header and its .cpp are
// plain ISO C++17 (no managed types, no <Windows.h>) even though they are
// compiled inside a /clr project - the managed side (StudioSettings.h) marshals
// to/from this struct. Keep the field list in sync with CQYHStudio.config.json.
// =============================================================================
struct ToolConfig
{
    // NewServer\bin folder the servers run from (global_config.lua, globalconfig\,
    // one sub-folder per server, log\). Empty = auto-detect by walking up from
    // the exe looking for it.
    std::wstring ServersPath;

    // MySQL game DB connection.
    std::wstring DbHost;
    int DbPort;
    std::wstring DbUser;
    std::wstring DbPass;

    // Schema holding the game data (user, role, guild, ...): cqyh_name.
    std::wstring GameSchema;

    // Schema holding the log tables written by the datalog server: cqyh_log.
    std::wstring LogSchema;

    // Folder the runtime-loaded .xaml files are read from. Empty = the "Xaml"
    // folder next to the exe. Point it at the project's Xaml folder to edit the
    // UI live without rebuilding.
    std::wstring XamlRoot;

    // Navigation page file (e.g. "Dashboard.xaml") shown on last exit.
    std::wstring LastSection;

    // Main window geometry restored at startup.
    int WindowWidth;
    int WindowHeight;
    bool WindowMaximized;

    // Servers page: launch the server batch files hidden (Open Internal) instead of
    // in their own console windows (Open External).
    bool ServerLaunchHidden;

    // Servers page: launch each server as a tab of one Windows Terminal window (overrides ServerLaunchHidden).
    bool ServerLaunchTerminal;

    // Servers page: Start All / Start launch the optional servers (gm, mgate, mobile) only when true.
    bool ServerOptionalEnabled;

    // Servers page: which build to start - "Debug" (<name>64_d.exe) or "Release" (<name>64.exe).
    std::wstring ServerConfig;

    // Client page. ClientPath is the UE3 folder of the game client (the one holding Binaries\Win64 and MMOGame\).
    // Empty = auto-detect by walking up from the exe looking for Client\client\UE3.
    std::wstring ClientPath;
    std::wstring ClientArch;        // "Win64" | "Win32"
    std::wstring ClientConfig;      // "Release" | "Debug" | "Shipping"
    std::wstring ClientRenderer;    // "dx11" | "dx9" | "default"
    std::wstring ClientWindowMode;  // "default" | "windowed" | "fullscreen"
    int  ClientResX;                // 0 = leave to the game's own settings
    int  ClientResY;
    bool ClientShowLog;             // -log console window
    bool ClientSdot;                // -sdot (skip the seller's login SDK)
    bool ClientNoSplash;
    bool ClientNoVSync;
    bool ClientConnect;             // pass -ip=... so the login screen targets the server below
    int  ClientAreaId;
    int  ClientGroupId;
    std::wstring ClientHost;
    int  ClientPort;
    std::wstring ClientServerName;
    std::wstring ClientExtraArgs;

    // Loads from configPath (a JSON file). If the file doesn't exist, can't be
    // opened, or fails to parse, returns a ToolConfig with the defaults
    // (does NOT throw). Missing or mistyped members keep their defaults.
    static ToolConfig Load(const std::wstring& configPath);

    // Writes this config to configPath as pretty-printed JSON (creates the
    // parent directory if missing). Best-effort: never throws, errors ignored.
    void Save(const std::wstring& configPath) const;
};

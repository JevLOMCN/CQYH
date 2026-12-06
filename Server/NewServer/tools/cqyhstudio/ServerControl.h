#pragma once

// =============================================================================
// CQYHStudio - ServerControl
//
// Start / stop / status for the CQYH server processes under <ServersPath>
// (NewServer\bin), mirroring start_servers_d.bat / start_servers_wt.ps1:
//   guardserver (from _GUARD, "cmd" argument), nameserver, dbserver, manageserver,
//   datalogserver, gameserver, loginserver, balanceserver, gateserver, and the
//   optional gmserver, mgateserver and mobileserver.
// Every server runs with NewServer\bin as its working directory (it loads
// global_config.lua and globalconfig\ from there). Each one is built as
// <name>\<name>64.exe (Release) or <name>\<name>64_d.exe (Debug); Start launches
// whichever exists (the newer one when both do) and status matches either image.
// Status polling and actions are blocking: call them from a worker thread.
// Failures are returned as text, never thrown.
// =============================================================================

namespace CQYHStudio {

    using namespace System;
    using namespace System::Collections::Generic;

    // One grid row. Properties only (the DataGrid binds to them).
    public ref class ServerRow {
    public:
        property int     Index;
        property String^ Name;
        property String^ ProcessName;
        property String^ Status;     // Running / Stopped / Not built ...
        property String^ Pid;
        property String^ Uptime;
        property String^ Memory;
    };

    public ref class ServerDef {
    public:
        ServerDef(String^ name, String^ folder, String^ exeBase, String^ logPrefix, int kind)
        {
            Name = name; Folder = folder; ExeBase = exeBase; LogPrefix = logPrefix; Kind = kind;
        }
        String^ Name;
        String^ Folder;     // sub-folder of ServersPath holding the exe
        String^ ExeBase;    // e.g. "gameserver64": the image is <ExeBase>.exe or <ExeBase>_d.exe
        String^ LogPrefix;  // start of the log file names under log\<date>\ (e.g. "game_server")
        int     Kind;       // 0 core, 1 optional (gm / mgate / mobile), 2 guard (started with the "cmd" argument)
    };

    public ref class ServerControl {
    public:
        ServerControl();

        property String^ ServersPath;
        // true = start servers with no console window.
        property bool    LaunchHidden;
        // true = each server opens as a tab of one Windows Terminal window (wt.exe); wins over LaunchHidden.
        property bool    LaunchTerminal;
        // false = the optional servers (gm, mgate, mobile) are never started by Start All.
        property bool    OptionalEnabled;
        // "Debug" = <ExeBase>_d.exe, "Release" = <ExeBase>.exe. Start uses only that build; the other is ignored.
        property String^ Configuration;
        static bool IsOptional(int index);

        // UE3 client folder. When set, every Snapshot() also rewrites LauncherSkin3.0\js\cache\8857\server.json so the
        // launcher's server list shows the real state (green = online, grey = maintenance). Empty = do nothing.
        static property String^ LauncherClientPath;

        static int Count();
        static String^ NameOf(int index);

        // Order used by "Start All" and "Stop All" (the reverse).
        static array<int>^ StartOrder();
        static array<int>^ StopOrder();

        // Current state of every server.
        List<ServerRow^>^ Snapshot();

        // Each returns a one-line result ("Started gameserver", "dbserver: not built: ...", ...).
        String^ Start(int index);
        String^ Stop(int index);

        // The Lua config file that mostly drives that server (null when missing / path unset).
        String^ ConfigPath(int index);

        // Players online: the last "login/logout, total N" line in the log of the running dbserver process `pid`
        // (the db server keeps that count). 0 when the log has no such line yet; -1 when it cannot be read.
        int OnlineCount(String^ dbserverPid);

        // <ServersPath>\log (all servers write date folders there).
        String^ LogFolder(int index);
        // Newest non-empty log of that server in the newest date folder; null when none.
        String^ LatestLog(int index);
        // The log of the running process `pid` (the file name carries the pid), even while it is still empty;
        // falls back to LatestLog(index) when pid is empty or no such file exists.
        String^ LatestLog(int index, String^ pid);

    private:
        static List<ServerDef^>^ s_defs;
        static void EnsureDefs();   // fills s_defs on first use

        Dictionary<int, List<int>^>^ Find(Dictionary<int, DateTime>^ started);
        bool UnderServersPath(String^ exePath);
        // Writes the launcher server list status (see LauncherClientPath). Never throws.
        static void PublishLauncherStatus(List<ServerRow^>^ rows);
        String^ ExePath(ServerDef^ def);
        String^ FindTerminal();            // wt.exe: bundled Server\terminal-*\ first, else PATH; nullptr if none   // newest existing <ExeBase>[_d].exe, or nullptr
    };
}
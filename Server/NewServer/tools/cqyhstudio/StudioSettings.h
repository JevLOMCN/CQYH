#pragma once

// =============================================================================
// CQYHStudio - StudioSettings  (managed mirror of the native ToolConfig)
//
// The on-disk JSON config is read/written by the plain-C++ ToolConfig
// (ToolConfig.h / .cpp, rapidjson). C++/CLI does not allow non-trivial native
// aggregates (std::wstring-bearing structs) as ref class members, so the UI
// never holds a ToolConfig - it holds this managed copy, and ToolConfig only
// ever exists as a transient local inside Load()/Save() below.
// =============================================================================

#include "ToolConfig.h"

#include <msclr/marshal_cppstd.h>
#include <string>

namespace CQYHStudio {

    using namespace System;

    public ref class StudioSettings {
    public:
        String^ ServersPath;
        String^ DbHost;
        int     DbPort;
        String^ DbUser;
        String^ DbPass;
        String^ GameSchema;
        String^ LogSchema;
        String^ XamlRoot;
        String^ LastSection;
        int     WindowWidth;
        int     WindowHeight;
        bool    WindowMaximized;
        bool    ServerLaunchHidden;
        bool    ServerLaunchTerminal;
        bool    ServerOptionalEnabled;

        String^ ServerConfig;   // "Debug" | "Release"

        // Client page (see ToolConfig.h for the meaning of each field)
        String^ ClientPath;
        String^ ClientArch;
        String^ ClientConfig;
        String^ ClientRenderer;
        String^ ClientWindowMode;
        int     ClientResX;
        int     ClientResY;
        bool    ClientShowLog;
        bool    ClientSdot;
        bool    ClientNoSplash;
        bool    ClientNoVSync;
        bool    ClientConnect;
        int     ClientAreaId;
        int     ClientGroupId;
        String^ ClientHost;
        int     ClientPort;
        String^ ClientServerName;
        String^ ClientExtraArgs;

        StudioSettings()
            : ServersPath(String::Empty)
            , DbHost(String::Empty)
            , DbPort(3306)
            , DbUser(String::Empty)
            , DbPass(String::Empty)
            , GameSchema(String::Empty)
            , LogSchema("cqyh_log")
            , XamlRoot(String::Empty)
            , LastSection(String::Empty)
            , WindowWidth(1400)
            , WindowHeight(860)
            , WindowMaximized(false)
            , ServerLaunchHidden(true)
            , ServerLaunchTerminal(false)
            , ServerOptionalEnabled(false)
            , ServerConfig("Debug")
            , ClientPath(String::Empty)
            , ClientArch("Win64")
            , ClientConfig("Release")
            , ClientRenderer("dx11")
            , ClientWindowMode("default")
            , ClientResX(0)
            , ClientResY(0)
            , ClientShowLog(true)
            , ClientSdot(true)
            , ClientNoSplash(false)
            , ClientNoVSync(false)
            , ClientConnect(true)
            , ClientAreaId(1)
            , ClientGroupId(1)
            , ClientHost("127.0.0.1")
            , ClientPort(8701)
            , ClientServerName("Legend")
            , ClientExtraArgs(String::Empty)
        {
        }

        // Reads the JSON config at `path`. Never throws for a missing/corrupt
        // file - ToolConfig::Load falls back to its built-in defaults.
        static StudioSettings^ Load(String^ path)
        {
            ToolConfig native = ToolConfig::Load(ToNative(path));

            StudioSettings^ settings = gcnew StudioSettings();
            settings->ServersPath     = ToManaged(native.ServersPath);
            settings->DbHost          = ToManaged(native.DbHost);
            settings->DbPort          = native.DbPort;
            settings->DbUser          = ToManaged(native.DbUser);
            settings->DbPass          = ToManaged(native.DbPass);
            settings->GameSchema      = ToManaged(native.GameSchema);
            settings->LogSchema     = ToManaged(native.LogSchema);
            settings->XamlRoot        = ToManaged(native.XamlRoot);
            settings->LastSection     = ToManaged(native.LastSection);
            settings->WindowWidth     = native.WindowWidth;
            settings->WindowHeight    = native.WindowHeight;
            settings->WindowMaximized = native.WindowMaximized;
            settings->ServerLaunchHidden = native.ServerLaunchHidden;
            settings->ServerLaunchTerminal = native.ServerLaunchTerminal;
            settings->ServerOptionalEnabled = native.ServerOptionalEnabled;
            settings->ServerConfig     = ToManaged(native.ServerConfig);
            settings->ClientPath       = ToManaged(native.ClientPath);
            settings->ClientArch       = ToManaged(native.ClientArch);
            settings->ClientConfig     = ToManaged(native.ClientConfig);
            settings->ClientRenderer   = ToManaged(native.ClientRenderer);
            settings->ClientWindowMode = ToManaged(native.ClientWindowMode);
            settings->ClientResX       = native.ClientResX;
            settings->ClientResY       = native.ClientResY;
            settings->ClientShowLog    = native.ClientShowLog;
            settings->ClientSdot       = native.ClientSdot;
            settings->ClientNoSplash   = native.ClientNoSplash;
            settings->ClientNoVSync    = native.ClientNoVSync;
            settings->ClientConnect    = native.ClientConnect;
            settings->ClientAreaId     = native.ClientAreaId;
            settings->ClientGroupId    = native.ClientGroupId;
            settings->ClientHost       = ToManaged(native.ClientHost);
            settings->ClientPort       = native.ClientPort;
            settings->ClientServerName = ToManaged(native.ClientServerName);
            settings->ClientExtraArgs  = ToManaged(native.ClientExtraArgs);
            return settings;
        }

        // Best-effort write of this config to `path` (ToolConfig::Save swallows
        // I/O errors - a failed settings save must never take the app down).
        void Save(String^ path)
        {
            ToolConfig native;
            native.ServersPath     = ToNative(ServersPath);
            native.DbHost          = ToNative(DbHost);
            native.DbPort          = DbPort;
            native.DbUser          = ToNative(DbUser);
            native.DbPass          = ToNative(DbPass);
            native.GameSchema      = ToNative(GameSchema);
            native.LogSchema     = ToNative(LogSchema);
            native.XamlRoot        = ToNative(XamlRoot);
            native.LastSection     = ToNative(LastSection);
            native.WindowWidth     = WindowWidth;
            native.WindowHeight    = WindowHeight;
            native.WindowMaximized = WindowMaximized;
            native.ServerLaunchHidden = ServerLaunchHidden;
            native.ServerLaunchTerminal = ServerLaunchTerminal;
            native.ServerOptionalEnabled = ServerOptionalEnabled;
            native.ServerConfig     = ToNative(ServerConfig);
            native.ClientPath       = ToNative(ClientPath);
            native.ClientArch       = ToNative(ClientArch);
            native.ClientConfig     = ToNative(ClientConfig);
            native.ClientRenderer   = ToNative(ClientRenderer);
            native.ClientWindowMode = ToNative(ClientWindowMode);
            native.ClientResX       = ClientResX;
            native.ClientResY       = ClientResY;
            native.ClientShowLog    = ClientShowLog;
            native.ClientSdot       = ClientSdot;
            native.ClientNoSplash   = ClientNoSplash;
            native.ClientNoVSync    = ClientNoVSync;
            native.ClientConnect    = ClientConnect;
            native.ClientAreaId     = ClientAreaId;
            native.ClientGroupId    = ClientGroupId;
            native.ClientHost       = ToNative(ClientHost);
            native.ClientPort       = ClientPort;
            native.ClientServerName = ToNative(ClientServerName);
            native.ClientExtraArgs  = ToNative(ClientExtraArgs);
            native.Save(ToNative(path));
        }

    private:
        static std::wstring ToNative(String^ value)
        {
            if (value == nullptr)
            {
                return std::wstring();
            }
            return msclr::interop::marshal_as<std::wstring>(value);
        }

        static String^ ToManaged(const std::wstring& value)
        {
            return gcnew String(value.c_str());
        }
    };
}
